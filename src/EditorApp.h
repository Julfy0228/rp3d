#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include "Scene.h"
#include "UndoManager.h"
#include "Native.h"
#include "panels/PropertiesPanel.h"
#include "panels/ObjectsPanel.h"
#include "panels/ScenePanel.h"
#include "panels/StylePanel.h"

class EditorApp
{
    friend struct EditorTest;
    enum class Action { None, New, Open, Save, SaveAs, Undo, Redo, Close };
    GLFWwindow* window = nullptr;
    Scene scene;
    UndoManager undo_manager;
    ObjectsPanel objects_panel;
    ScenePanel scene_panel;
    StylePanel style_panel;
    PropertiesPanel properties_panel;
    native::Caption caption;
    bool glfw_ready = false, platform_ready = false, gl_ready = false;
    bool drawing = false;
    bool suppress_drag = false;
    bool quit = false, reset_layout = false, open_after_discard = false;
    Action action = Action::None, pending = Action::None, continuation = Action::None;
    std::filesystem::path file;
    std::string last_title, error;
#ifndef _WIN32
    bool save_dialog = false;
    std::string path_input;
#endif

    bool init_window();
    bool init_imgui();
    void frame();
    void menus();
    void draw_title();
    void handle_actions();
    void apply_file(const std::filesystem::path& path, bool saving);
    void choose(bool saving);
    void reset_interaction(bool new_document);
    void shutdown();

public:
    EditorApp() = default;
    ~EditorApp();
    bool init(bool hidden = false);
    void run();
};
