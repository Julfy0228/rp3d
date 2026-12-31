#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define GLFW_EXPOSE_NATIVE_WIN32
#include <windows.h>
#endif
#include "EditorApp.h"
#ifdef _WIN32
#include <GLFW/glfw3native.h>
#endif
#include "SceneEdit.h"
#include <imgui_internal.h>
#include <chrono>
#include <iostream>
#include <fstream>
#include <stdexcept>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

struct EditorTest
{
    static void run(const char* screenshot, float font_scale)
    {
        EditorApp app;
        CHECK(app.init(true));
        ImGui::GetIO().IniFilename=nullptr;
        if (font_scale>0)
        {
            ImGui::GetIO().ConfigDpiScaleFonts=false;
            ImGui::GetStyle().FontScaleDpi=font_scale;
        }
        auto frame=[&] {
            glfwSwapBuffers(app.window);
            glfwPollEvents();
            app.frame();
            CHECK(glGetError()==GL_NO_ERROR);
        };
        auto& scene=app.scene;
        using Action=EditorApp::Action;
        frame();
        auto g=scene.create_node<Group>();
        g->name="Tools";
        auto a=scene.create_node<Item>();
        a->name="Bracket";
        a->vertices={{0,0},{16,0},{16,4},{6,4},{6,12},{0,12}};
        a->color={70,133,250,255};
        a->selected=true;
        app.undo_manager.mark_saved(scene);
        app.undo_manager.begin_edit(scene);
        a->thickness=5;
        app.undo_manager.commit_edit(scene);
        for (int i=0;i<5;++i) frame();
        CHECK(app.undo_manager.modified());
        for (auto name : {"###ObjectsPanel","###ScenePanel","###PropertiesPanel"})
        {
            auto* p=ImGui::FindWindowByName(name);
            CHECK(p && p->DockIsActive && p->Size.x>100);
            std::cout << name << " " << p->Size.x << "x" << p->Size.y << std::endl;
        }
#ifdef _WIN32
        auto hwnd=glfwGetWin32Window(app.window);
        auto hit=[&](int x,int y) {
            POINT p{x,y};
            ClientToScreen(hwnd,&p);
            return SendMessageW(hwnd,WM_NCHITTEST,0,MAKELPARAM(p.x,p.y));
        };
        RECT client;
        GetClientRect(hwnd,&client);
        auto& bar=app.caption;
        std::cout<<"Caption "<<bar.height<<" menu "<<bar.menu_end<<" button "<<bar.button_width<<std::endl;
        CHECK(bar.installed && bar.menu_end>70 && bar.height>=28);
        int y=bar.height/2;
        CHECK(hit(50,y)==HTCLIENT && hit(client.right/2,y)==HTCAPTION);
        CHECK(hit(client.right-10,y)==HTCLOSE);
        CHECK(hit(client.right-3*bar.button_width/2,y)==HTMAXBUTTON);
        CHECK(hit(client.right-5*bar.button_width/2,y)==HTMINBUTTON);
        CHECK(hit(120,1)==HTTOP);
        auto* viewport=ImGui::FindWindowByName("###ScenePanel");
        ImGui::FocusWindow(viewport);
        ImGui::GetIO().AddKeyEvent(ImGuiKey_R,true);
        frame();
        ImGui::GetIO().AddKeyEvent(ImGuiKey_R,false);
        frame();
        if (screenshot)
        {
            if (font_scale>0)
            {
                auto sample=scene.create_node<Group>(g.get());
                sample->name="A nested group with a very long name";
                auto child=scene.create_node<Item>(sample.get());
                child->name="Hidden item";
                child->visible=false;
                edit::clear_selection(scene.root);
                child->selected=true;
                ImGui::GetIO().AddKeyEvent(ImGuiKey_F2,true);
                frame();
                ImGui::GetIO().AddKeyEvent(ImGuiKey_F2,false);
                frame();
                frame();
                CHECK(ImGui::GetIO().WantTextInput);
                ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape,true);
                frame();
                ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape,false);
                frame();
                edit::clear_selection(scene.root);
                a->selected=true;
                frame();
                frame();
            }
            int w,h;
            glfwGetFramebufferSize(app.window,&w,&h);
            std::vector<unsigned char> data(4*w*h);
            glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,data.data());
            std::cout << "Title bar background: " << int(data[4*((h-16)*w+w/3)]) << std::endl;
            CHECK(data[4*((h-16)*w+w/3)]>0);
            BITMAPINFOHEADER info{};
            info.biSize=sizeof(info);
            info.biWidth=w; info.biHeight=h; info.biPlanes=1; info.biBitCount=32;
            BITMAPFILEHEADER header{};
            header.bfType=0x4D42;
            header.bfOffBits=sizeof(header)+sizeof(info);
            header.bfSize=header.bfOffBits+DWORD(data.size());
            std::ofstream out(screenshot,std::ios::binary);
            out.write(reinterpret_cast<char*>(&header),sizeof(header));
            out.write(reinterpret_cast<char*>(&info),sizeof(info));
            out.write(reinterpret_cast<char*>(data.data()),data.size());
            if (font_scale>0) return;
        }
#endif
        auto& io=ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl,true);
        io.AddKeyEvent(ImGuiKey_Z,true);
        frame();
        io.AddKeyEvent(ImGuiKey_Z,false);
        frame();
        CHECK(!app.undo_manager.modified() && app.undo_manager.can_redo());
        io.AddKeyEvent(ImGuiMod_Shift,true);
        io.AddKeyEvent(ImGuiKey_Z,true);
        frame();
        io.AddKeyEvent(ImGuiKey_Z,false);
        io.AddKeyEvent(ImGuiMod_Shift,false);
        io.AddKeyEvent(ImGuiMod_Ctrl,false);
        frame();
        CHECK(static_cast<Item*>(edit::find(scene.root,2))->thickness==5);
        auto path=std::filesystem::temp_directory_path() / ("rp3d-test-"+
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".rp3d");
        app.apply_file(path,true);
        CHECK(app.error.empty() && !app.undo_manager.modified());
        app.action=Action::New;
        frame();
        CHECK(scene.root.children.empty() && app.file.empty());
        app.apply_file(path,false);
        CHECK(app.error.empty() && scene.root.children.size()==2);
        std::filesystem::remove(path);
        auto* restored=static_cast<Item*>(edit::find(scene.root,2));
        restored->selected=true;
        for (auto size : {glm::ivec2(1,512),glm::ivec2(512,1),glm::ivec2(8,8),glm::ivec2(32,16)})
        {
            restored->vertices={{0,0},{size.x,0},size,{0,size.y}};
            auto before=restored->vertices;
            frame();
            CHECK(before==restored->vertices);
        }
        auto press=[&](ImGuiKey key,bool ctrl=false) {
            if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl,true);
            io.AddKeyEvent(key,true);
            frame();
            io.AddKeyEvent(key,false);
            if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl,false);
            frame();
        };
        // The visibility hit area stays inside the second row, next to its left inset.
        auto* tree=ImGui::FindWindowByName("###ObjectsPanel");
        const auto origin=tree->InnerRect.Min;
        const float row=ImGui::GetStyle().FontSizeBase * ImGui::GetStyle().FontScaleDpi + 2*ImGui::GetStyle().FramePadding.y;
        io.AddMousePosEvent(origin.x+tree->WindowPadding.x+row*.6f,
                            origin.y+tree->WindowPadding.y+row*1.5f+2.f);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left,true);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left,false);
        frame();
        CHECK(!edit::find(scene.root,2)->visible && edit::find(scene.root,1)->visible);
        press(ImGuiKey_Z,true);
        CHECK(edit::find(scene.root,2)->visible);

        // Pick through the viewport with no prior keyboard focus in that panel.
        edit::clear_selection(scene.root);
        ImGui::FocusWindow(ImGui::FindWindowByName("###PropertiesPanel"));
        frame();
        auto* view = ImGui::FindWindowByName("###ScenePanel");
        const auto center = view->InnerRect.GetCenter();
        io.AddMousePosEvent(center.x, center.y);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left,true);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left,false);
        frame();
        CHECK(edit::find(scene.root,2)->selected);
        CHECK(ImGui::GetCurrentContext()->NavWindow==view);
        press(ImGuiKey_Delete);
        CHECK(!edit::find(scene.root,2));
        press(ImGuiKey_Z,true);
        CHECK(edit::find(scene.root,2));

        for (auto panel : {"###ScenePanel","###ObjectsPanel"})
        {
            ImGui::FocusWindow(ImGui::FindWindowByName(panel));
            edit::clear_selection(scene.root);
            auto* item=edit::find(scene.root,2);
            item->selected=true;
            const auto rotation=edit::from_degrees({15,90,35});
            item->rotation=rotation;
            press(ImGuiKey_C,true);
            press(ImGuiKey_V,true);
            CHECK(scene.root.children.size()==3 && scene.root.children.back()->rotation==rotation);
            press(ImGuiKey_X,true);
            CHECK(scene.root.children.size()==2);
            press(ImGuiKey_V,true);
            CHECK(scene.root.children.size()==3);
            press(ImGuiKey_Delete);
            CHECK(scene.root.children.size()==2);
            item->selected=true;
            press(ImGuiKey_Delete);
            CHECK(!edit::find(scene.root,2));
            press(ImGuiKey_Z,true);
            CHECK(edit::find(scene.root,2) && edit::find(scene.root,2)->rotation==rotation);
        }
        ImGui::FocusWindow(ImGui::FindWindowByName("###ScenePanel"));
        edit::find(scene.root,2)->selected=true;
        press(ImGuiKey_F2);
        frame();
        CHECK(io.WantTextInput);
        press(ImGuiKey_Delete);
        CHECK(edit::find(scene.root,2));
        press(ImGuiKey_Escape);
#ifdef _WIN32
        for (int width : {870,1060,1250,970})
        {
            int before=ImGui::GetFrameCount();
            glfwSetWindowSize(app.window,width,width/2);
            GetClientRect(hwnd,&client);
            CHECK(ImGui::GetFrameCount()>before);
            CHECK(io.DisplaySize.x==client.right && io.DisplaySize.y==client.bottom);
            CHECK(viewport->Size.x>100 && viewport->Size.x<client.right);
        }
#endif
        glfwSetWindowSize(app.window,480,500);
        frame();
        frame();
        CHECK(app.caption.menu_end<150);
        app.undo_manager.capture_snapshot(scene);
        edit::find(scene.root,2)->visible=false;
        app.action=Action::Close;
        frame();
        CHECK(app.pending==Action::Close && !app.quit);
        frame();
        io.AddKeyEvent(ImGuiKey_Escape,true);
        frame();
        io.AddKeyEvent(ImGuiKey_Escape,false);
        frame();
        CHECK(app.pending==Action::None && !app.quit && app.undo_manager.modified());
    }
};
int main(int argc,char** argv) try
{
    EditorTest::run(argc>1 ? argv[1] : nullptr, argc>2 ? std::stof(argv[2]) : 0.f);
    return 0;
}
catch (const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
