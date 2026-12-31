#include "EditorApp.h"
#include "Assets.h"
#include "panels/PropertiesPanel.h"
#include "panels/ObjectsPanel.h"
#include "panels/ScenePanel.h"
#include "panels/StylePanel.h"
#include "Native.h"
#include "Utils.h"

#include <iostream>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include "Project.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <ImGuizmo.h>
#include <IconsLucide.h>

void glfw_error_callback(int error, const char* description)
{
    std::cerr << "GLFW Error " << error << ": " << description << std::endl;
}

bool EditorApp::init(bool hidden)
{
    if (!init_window()) return false;
    if (!init_imgui()) return false;
    if (!scene_panel.init()) return false;
    if (!hidden) glfwShowWindow(window);
#ifdef _WIN32
    // Win32 stays inside its modal resize loop until the user lets go of the border.
    glfwSetWindowUserPointer(window,this);
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow* w, int width, int height) {
        auto* app = static_cast<EditorApp*>(glfwGetWindowUserPointer(w));
        if (width <= 0 || height <= 0 || app->drawing || app->quit ||
            glfwGetCurrentContext() != w || glfwGetWindowAttrib(w,GLFW_ICONIFIED)) return;
        app->frame();
        glfwSwapBuffers(w);
    });
#endif
    return true;
}

bool EditorApp::init_window()
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return false;
    glfw_ready = true;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
#ifdef __linux__
    glfwWindowHintString(GLFW_X11_CLASS_NAME, "rp3d");
    glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "rp3d");
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "rp3d");
#endif
    window = glfwCreateWindow(1280,720,"RP3D",nullptr,nullptr);
    if (!window) return false;
    native::install(window, caption);
    glfwSetWindowSizeLimits(window,360,260,GLFW_DONT_CARE,GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    return gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) != 0;
}

bool EditorApp::init_imgui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable |
                      ImGuiConfigFlags_ViewportsEnable;
    io.ConfigDpiScaleFonts = true;
    io.ConfigDpiScaleViewports = true;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    auto add_font = [&](const assets::Asset& font, float size, ImFontConfig& config, const ImWchar* glyphs) {
        // ImGui takes a mutable pointer even for borrowed, read-only font data.
        config.FontDataOwnedByAtlas = false;
        return io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(font.data), font.size,
                                              size, &config, glyphs);
    };
    ImFontConfig font_config;
    font_config.OversampleH = 2;
    font_config.OversampleV = 2;
    if (!add_font(assets::jetbrains_mono, 16.f, font_config, io.Fonts->GetGlyphRangesCyrillic())) return false;
    ImFontConfig icons;
    icons.MergeMode = true;
    icons.PixelSnapH = true;
    icons.GlyphMinAdvanceX = 17.f;
    icons.GlyphOffset.y = 2.f;
    static const ImWchar range[] = {ICON_MIN_LC,ICON_MAX_16_LC,0};
    if (!add_font(assets::lucide, 15.f, icons, range)) return false;

    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.FrameRounding = 4;
    style.PopupRounding = 6;
    style.TabRounding = 4;
    style.FramePadding = {6,3};
    style.ItemSpacing = {6,4};
    style.ItemInnerSpacing = {5,4};
    style.SeparatorTextPadding = {10,2};
    style.WindowPadding = {8,8};
    style.WindowMenuButtonPosition = ImGuiDir_None;
    auto c = style.Colors;
    c[ImGuiCol_WindowBg] = {.117f,.124f,.145f,1};
    c[ImGuiCol_MenuBarBg] = {.101f,.107f,.123f,1};
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_MenuBarBg];
    c[ImGuiCol_PopupBg] = {.14f,.15f,.17f,1};
    c[ImGuiCol_FrameBg] = {.17f,.19f,.23f,1};
    c[ImGuiCol_Button] = {.19f,.22f,.28f,1};
    c[ImGuiCol_ButtonActive] = {.22f,.42f,.76f,1};
    c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = {.14f,.15f,.18f,1};
    c[ImGuiCol_TabSelected] = c[ImGuiCol_TabDimmedSelected] = {.18f,.20f,.24f,1};
    c[ImGuiCol_TabSelectedOverline] = {.37f,.61f,1,1};
    c[ImGuiCol_Border] = {.23f,.25f,.30f,.82f};
    c[ImGuiCol_Text] = {.86f,.88f,.92f,1};
    if (!(platform_ready=ImGui_ImplGlfw_InitForOpenGL(window,true))) return false;
    if (!(gl_ready=ImGui_ImplOpenGL3_Init("#version 330"))) return false;

    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    static void(*o_SetWindowTitle)(ImGuiViewport* vp, const char* title) = platform_io.Platform_SetWindowTitle;
    if (o_SetWindowTitle != nullptr)
    {
        platform_io.Platform_SetWindowTitle = [](ImGuiViewport* vp, const char* title)
        {
            std::string clean_title = StripIcons(title);
            o_SetWindowTitle(vp, clean_title.c_str());
        };
    }
    return true;
}

void EditorApp::run()
{
    while (!quit)
    {
        glfwPollEvents();
        if (glfwWindowShouldClose(window))
        {
            glfwSetWindowShouldClose(window, GLFW_FALSE);
            if (pending == Action::None) action = Action::Close;
        }
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) && action == Action::None)
        {
            glfwWaitEventsTimeout(.1);
            continue;
        }
        frame();
        glfwSwapBuffers(window);
    }
}

void EditorApp::frame()
{
    drawing = true;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    auto& io = ImGui::GetIO();
    const bool popup = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (!popup && !io.WantTextInput && action == Action::None)
    {
        if (io.KeyCtrl && !io.KeyAlt && !ImGui::IsMouseDown(0))
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Z,false)) action = io.KeyShift ? Action::Redo : Action::Undo;
            else if (ImGui::IsKeyPressed(ImGuiKey_Y,false)) action = Action::Redo;
            else if (ImGui::IsKeyPressed(ImGuiKey_S,false)) action = io.KeyShift ? Action::SaveAs : Action::Save;
            else if (ImGui::IsKeyPressed(ImGuiKey_N,false)) action = Action::New;
            else if (ImGui::IsKeyPressed(ImGuiKey_O,false)) action = Action::Open;
            else if (ImGui::IsKeyPressed(ImGuiKey_W,false)) action = Action::Close;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape,false) && undo_manager.cancel_edit(scene))
        {
            reset_interaction(false);
            suppress_drag = true;
        }
    }
    draw_title();
    const ImGuiID dock = ImGui::GetID("RP3D.Dock");
    auto* viewport = ImGui::GetMainViewport();
    if (reset_layout || !ImGui::DockBuilderGetNode(dock))
    {
        ImGui::DockBuilderRemoveNode(dock);
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, viewport->WorkSize);
        ImGuiID center = dock, left, right;
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Left,.19f,&left,&center);
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Right,.31f,&right,&center);
        ImGui::DockBuilderDockWindow("###ObjectsPanel",left);
        ImGui::DockBuilderDockWindow("###PropertiesPanel",right);
        ImGui::DockBuilderDockWindow("###ScenePanel",center);
        ImGui::DockBuilderFinish(dock);
        reset_layout = false;
    }
    ImGui::DockSpaceOverViewport(dock,viewport);
    auto* focus = ImGui::GetCurrentContext()->NavWindow;
    if (focus && (focus == ImGui::FindWindowByName("###ScenePanel") ||
                  focus == ImGui::FindWindowByName("###ObjectsPanel")) &&
        !popup && !io.WantTextInput && !io.KeyAlt && !io.KeySuper && action == Action::None &&
        !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0) && !ImGuizmo::IsUsing())
    {
        objects_panel.handle_shortcuts(scene, &undo_manager);
        scene_panel.handle_shortcuts();
    }
    handle_actions();

    objects_panel.draw(scene,&undo_manager);
    properties_panel.draw(scene,&undo_manager);
    if (!ImGui::IsMouseDown(0)) suppress_drag=false;
    scene_panel.draw(scene,&undo_manager,suppress_drag);
    style_panel.draw();
    if (!ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0) && !ImGuizmo::IsUsing())
        undo_manager.commit_edit(scene);

    ImGui::Render();
    int w,h;
    glfwGetFramebufferSize(window,&w,&h);
    glViewport(0,0,w,h);
    glClearColor(.10f,.11f,.13f,1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(window);
    }
    drawing = false;
}

void EditorApp::menus()
{
    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("New","Ctrl+N")) action=Action::New;
        if (ImGui::MenuItem("Open...","Ctrl+O")) action=Action::Open;
        ImGui::Separator();
        if (ImGui::MenuItem("Save","Ctrl+S")) action=Action::Save;
        if (ImGui::MenuItem("Save As...","Ctrl+Shift+S")) action=Action::SaveAs;
        ImGui::Separator();
        if (ImGui::MenuItem("Close","Ctrl+W")) action=Action::Close;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit"))
    {
        if (ImGui::MenuItem("Undo","Ctrl+Z",false,undo_manager.can_undo())) action=Action::Undo;
        if (ImGui::MenuItem("Redo","Ctrl+Shift+Z",false,undo_manager.can_redo())) action=Action::Redo;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View"))
    {
        scene_panel.draw_view_menu();
        ImGui::Separator();
        if (ImGui::MenuItem("Reset layout")) reset_layout=true;
        ImGui::MenuItem("Style editor",nullptr,&style_panel.show);
        ImGui::EndMenu();
    }
}

void EditorApp::draw_title()
{
    const std::string name = file.empty() ? "Untitled" : file.filename().u8string();
    const std::string title = (undo_manager.modified() ? "* " : "") + name + " - RP3D";
    if (title != last_title)
    {
        glfwSetWindowTitle(window,title.c_str());
        last_title=title;
    }

    auto* vp=ImGui::GetMainViewport();
    const float dpi=std::max(.75f,vp->DpiScale);
    float h=std::round(33.f*dpi);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6*dpi, std::round((h-16*dpi)*.5f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    if (ImGui::BeginMainMenuBar())
    {
        auto* draw=ImGui::GetWindowDrawList();
        const auto origin=ImGui::GetWindowPos();
        const float width=ImGui::GetWindowWidth();
        h=ImGui::GetWindowHeight();
        const float y=origin.y + std::floor(h*.5f);
        caption.height=int(h);
        caption.button_width=int(std::round(46*dpi));
        // Small extruded cube mark, matching the geometry editor.
        const float x=origin.x+18*dpi, r=9*dpi;
        ImVec2 top{x,y-r}, l{x-r,y-.5f*r}, c{x,y}, right{x+r,y-.5f*r}, bottom{x,y+r};
        draw->AddQuadFilled(top,right,c,l,IM_COL32(162,202,255,255));
        draw->AddQuadFilled(l,c,bottom,{x-r,y+.5f*r},IM_COL32(82,146,255,255));
        draw->AddQuadFilled(c,right,{x+r,y+.5f*r},bottom,IM_COL32(48,96,206,255));
        ImGui::SetCursorPosX(37*dpi);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(7*dpi,4*dpi));
        if (width<720*dpi)
        {
            if (ImGui::BeginMenu(ICON_LC_MENU))
            {
                menus();
                ImGui::EndMenu();
            }
        }
        else menus();
        ImGui::PopStyleVar();
        caption.menu_end=int(ImGui::GetCursorPosX()+6*dpi);
        const float buttons = caption.installed ? 3.f*caption.button_width : 0;
        const float left=origin.x+caption.menu_end+10*dpi;
        const float limit=origin.x+width-buttons-10*dpi;
        const float available=limit-left;
        if (available>42*dpi)
        {
            const std::string label = width>720*dpi ? name+u8"  —  RP3D" : name;
            const float length=ImGui::CalcTextSize(label.c_str()).x;
            const float leftTitle=std::max(left+10*dpi,std::min(origin.x+(width-length)*.5f,limit-length));
            if (undo_manager.modified()) draw->AddCircleFilled({leftTitle-9*dpi,y},3*dpi,IM_COL32(111,166,255,255));
            ImVec2 pos{leftTitle,y-ImGui::GetFontSize()*.5f};
            ImGui::RenderTextEllipsis(draw,pos,{limit,origin.y+h},limit,label.c_str(),nullptr,nullptr);
        }
        if (caption.installed)
        {
            auto hover=native::hover(window,caption);
            const auto ink=ImGui::GetColorU32(ImGuiCol_Text);
            for (int i=0;i<3;++i)
            {
                const float start=origin.x+width-buttons+i*caption.button_width;
                const float mid=std::floor(start+caption.button_width*.5f);
                const float half=std::round(5*dpi);
                if (int(hover)==i+1)
                    draw->AddRectFilled({start,origin.y},{start+caption.button_width,origin.y+h},
                        i==2 ? IM_COL32(196,43,28,255) : IM_COL32(255,255,255,27));
                if (i==0) draw->AddLine({mid-half,y},{mid+half,y},ink,dpi);
                else if (i==1)
                {
                    bool maximized=glfwGetWindowAttrib(window,GLFW_MAXIMIZED)!=0;
                    float d=maximized ? 2*dpi : 0;
                    if (maximized)
                    {
                        draw->AddLine({mid-half+d,y-half},{mid+half,y-half},ink,dpi);
                        draw->AddLine({mid+half,y-half},{mid+half,y+half-d},ink,dpi);
                    }
                    draw->AddRect({mid-half,y-half+d},{mid+half-d,y+half},ink,0,0,dpi);
                }
                else
                {
                    draw->AddLine({mid-half,y-half},{mid+half,y+half},ink,dpi);
                    draw->AddLine({mid-half,y+half},{mid+half,y-half},ink,dpi);
                }
            }
        }
        ImGui::EndMainMenuBar();
    }
    ImGui::PopStyleVar(2);
}

void EditorApp::reset_interaction(bool new_document)
{
    objects_panel.reset();
    properties_panel.reset();
    scene_panel.reset(new_document);
    ImGui::ClearActiveID();
    ImGui::ClearDragDrop();
    if (new_document) undo_manager.clear();
}

void EditorApp::apply_file(const std::filesystem::path& path, bool saving)
{
    if (saving)
    {
        if (!project::save(scene,path,error)) { continuation=Action::None; return; }
        file=path;
        undo_manager.mark_saved(scene);
        action=continuation;
        continuation=Action::None;
    }
    else if (project::load(scene,path,error))
    {
        file=path;
        reset_interaction(true);
    }
}

void EditorApp::choose(bool saving)
{
#ifdef _WIN32
    auto path=native::choose_file(window,saving,file,error);
    if (!path.empty()) apply_file(path,saving);
    else continuation=Action::None;
#else
    save_dialog=saving;
    path_input=file.u8string();
    ImGui::OpenPopup("Project path");
#endif
}

void EditorApp::handle_actions()
{
    Action next=action;
    action=Action::None;
    if (next!=Action::None)
    {
        undo_manager.commit_edit(scene);
        if ((next==Action::New || next==Action::Open || next==Action::Close) && undo_manager.modified())
        {
            pending=next;
            ImGui::OpenPopup("Save changes?");
        }
        else if (next==Action::SaveAs || (next==Action::Save && file.empty())) choose(true);
        else if (next==Action::Save) apply_file(file,true);
        else if (next==Action::Open) choose(false);
        else if (next==Action::New) { scene=Scene{}; file.clear(); reset_interaction(true); }
        else if (next==Action::Close) quit=true;
        else if ((next==Action::Undo && undo_manager.undo(scene)) ||
                 (next==Action::Redo && undo_manager.redo(scene))) reset_interaction(false);
    }

    if (ImGui::BeginPopupModal("Save changes?",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Save changes to the current project?");
        if (ImGui::Button("Save",{90,0}))
        {
            continuation=pending;
            pending=Action::None;
            action=Action::Save;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard",{90,0}))
        {
            auto proceed=pending;
            pending=Action::None;
            ImGui::CloseCurrentPopup();
            if (proceed==Action::Open) open_after_discard=true;
            else if (proceed==Action::Close) quit=true;
            else { scene=Scene{}; file.clear(); reset_interaction(true); }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel",{90,0}) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            pending=Action::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (open_after_discard)
    {
        open_after_discard=false;
        choose(false);
    }
#ifndef _WIN32
    if (ImGui::BeginPopupModal("Project path",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::SetNextItemWidth(400);
        ImGui::InputText("##file",&path_input);
        if (ImGui::Button(save_dialog ? "Save" : "Open") && !path_input.empty())
        {
            auto path=std::filesystem::u8path(path_input);
            if (save_dialog && !path.has_extension()) path+=".rp3d";
            if (save_dialog && std::filesystem::exists(path))
                ImGui::OpenPopup("Replace existing file?");
            else { apply_file(path,save_dialog); ImGui::CloseCurrentPopup(); }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            continuation=Action::None;
            ImGui::CloseCurrentPopup();
        }
        bool replace=false;
        if (ImGui::BeginPopupModal("Replace existing file?",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (ImGui::Button("Replace")) { replace=true; ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (replace)
        {
            auto path=std::filesystem::u8path(path_input);
            if (!path.has_extension()) path+=".rp3d";
            apply_file(path,true);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
#endif
    if (!error.empty() && !ImGui::IsPopupOpen("Project error")) ImGui::OpenPopup("Project error");
    if (ImGui::BeginPopupModal("Project error",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted(error.c_str());
        if (ImGui::Button("OK")) { error.clear(); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
}

EditorApp::~EditorApp() { shutdown(); }

void EditorApp::shutdown()
{
    if (!glfw_ready) return;
    if (window)
    {
#ifdef _WIN32
        glfwSetFramebufferSizeCallback(window,nullptr);
        glfwSetWindowUserPointer(window,nullptr);
#endif
        scene_panel.shutdown();
        if (gl_ready) ImGui_ImplOpenGL3_Shutdown();
        if (platform_ready) ImGui_ImplGlfw_Shutdown();
        if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
        native::uninstall(window,caption);
        glfwDestroyWindow(window);
        window=nullptr;
    }
    glfwTerminate();
    glfw_ready=false;
}
