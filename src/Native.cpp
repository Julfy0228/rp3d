#include "Native.h"
#include <algorithm>
#include <vector>

#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define GLFW_EXPOSE_NATIVE_WIN32
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#endif

namespace native
{
#ifdef _WIN32
namespace
{
    constexpr UINT_PTR subclass_id = 1;

    Button button_at(HWND hwnd, const Caption& bar, POINT point)
    {
        RECT client;
        GetClientRect(hwnd, &client);
        if (!bar.button_width || !PtInRect(&client, point) || point.y >= bar.height)
            return Button::none;
        int index = (client.right - 1 - point.x) / bar.button_width;
        if (index == 0) return Button::close;
        if (index == 1) return Button::maximize;
        if (index == 2) return Button::minimize;
        return Button::none;
    }

    LRESULT CALLBACK frame_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
    {
        auto& bar = *reinterpret_cast<Caption*>(data);
        switch (msg)
        {
        case WM_NCCALCSIZE:
            if (wp)
            {
                auto& area = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp)->rgrc[0];
                const LONG top = area.top;
                DefSubclassProc(hwnd, msg, wp, lp);
                // Keep the side and bottom resize borders. Exclude the invisible
                // top border from the client area on maximized windows.
                UINT dpi = GetDpiForWindow(hwnd);
                int border = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
                             GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                area.top = top + (IsZoomed(hwnd) ? border : 0);
                return 0;
            }
            break;
        case WM_NCHITTEST:
        {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            RECT client;
            GetClientRect(hwnd, &client);
            if (!IsZoomed(hwnd))
            {
                UINT dpi = GetDpiForWindow(hwnd);
                int corner = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                             GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                if (pt.y < MulDiv(5, dpi, 96))
                {
                    if (pt.x < corner) return HTTOPLEFT;
                    if (pt.x >= client.right - corner) return HTTOPRIGHT;
                    return HTTOP;
                }
            }
            if (!PtInRect(&client, pt)) break;
            switch (button_at(hwnd, bar, pt))
            {
            case Button::minimize: return HTMINBUTTON;
            case Button::maximize: return HTMAXBUTTON; // Windows 11 Snap Layouts
            case Button::close: return HTCLOSE;
            default: break;
            }
            if (pt.y < bar.height && pt.x >= bar.menu_end) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_NCLBUTTONDBLCLK:
        case WM_NCLBUTTONDOWN:
            if (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)
            {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ScreenToClient(hwnd, &pt);
                bar.pressed = button_at(hwnd, bar, pt);
                SetCapture(hwnd);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (bar.pressed != Button::none)
            {
                Button pressed = bar.pressed;
                bar.pressed = Button::none;
                ReleaseCapture();
                if (pressed == button_at(hwnd, bar, {GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))
                {
                    UINT action = pressed == Button::close ? SC_CLOSE :
                                  pressed == Button::minimize ? SC_MINIMIZE :
                                  IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE;
                    PostMessageW(hwnd, WM_SYSCOMMAND, action, 0);
                }
                return 0;
            }
            break;
        case WM_CAPTURECHANGED:
            bar.pressed = Button::none;
            break;
        case WM_NCACTIVATE:
            return DefWindowProcW(hwnd, msg, wp, -1);
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, frame_proc, subclass_id);
            bar.installed = false;
            break;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
}
#endif

void install(GLFWwindow* window, Caption& bar)
{
#ifdef _WIN32
    HWND hwnd = glfwGetWin32Window(window);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    RECT before;
    GetClientRect(hwnd,&before);
    bar.installed = SetWindowSubclass(hwnd, frame_proc, subclass_id, reinterpret_cast<DWORD_PTR>(&bar)) != FALSE;
    if (bar.installed)
    {
        MARGINS margins{0,0,1,0};
        DwmExtendFrameIntoClientArea(hwnd, &margins);
        SetWindowPos(hwnd, nullptr, 0,0,0,0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOACTIVATE | SWP_FRAMECHANGED);
        // Keep the requested GLFW client extent when replacing the OS caption.
        RECT after, outer;
        GetClientRect(hwnd,&after);
        GetWindowRect(hwnd,&outer);
        SetWindowPos(hwnd, nullptr, 0,0, outer.right-outer.left + before.right-after.right,
                     outer.bottom-outer.top + before.bottom-after.bottom,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
#endif
}

void uninstall(GLFWwindow* window, Caption& bar)
{
#ifdef _WIN32
    if (bar.installed) RemoveWindowSubclass(glfwGetWin32Window(window), frame_proc, subclass_id);
#endif
    bar.installed = false;
}

Button hover(GLFWwindow* window, const Caption& bar)
{
#ifdef _WIN32
    POINT pt;
    HWND hwnd = glfwGetWin32Window(window);
    if (bar.installed && GetCursorPos(&pt) && WindowFromPoint(pt) == hwnd && ScreenToClient(hwnd,&pt))
        return button_at(hwnd,bar,pt);
#endif
    return Button::none;
}

std::filesystem::path choose_file(GLFWwindow* window, bool saving,
                                  const std::filesystem::path& current, std::string& error)
{
#ifdef _WIN32
    std::vector<wchar_t> text(32768);
    if (saving && current.native().size() < text.size())
        std::copy(current.native().begin(), current.native().end(), text.begin());
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = glfwGetWin32Window(window);
    dialog.lpstrFilter = L"RP3D projects (*.rp3d)\0*.rp3d\0All files\0*.*\0";
    dialog.lpstrDefExt = L"rp3d";
    dialog.lpstrFile = text.data();
    dialog.nMaxFile = static_cast<DWORD>(text.size());
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY |
                   (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (saving ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) return text.data();
    if (CommDlgExtendedError()) error = "Could not open the file dialog.";
#endif
    return {};
}

std::filesystem::path executable_dir(const char* argv0)
{
#ifdef _WIN32
    std::vector<wchar_t> path(32768);
    if (GetModuleFileNameW(nullptr, path.data(), DWORD(path.size())))
        return std::filesystem::path(path.data()).parent_path();
#elif defined(__linux__)
    std::error_code ec;
    auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) return exe.parent_path();
#endif
    return std::filesystem::absolute(argv0).parent_path();
}
}
