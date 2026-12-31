#pragma once

#include <Scene.h>
#include <memory>
#include <ImGuizmo.h>

class Renderer;
class UndoManager;

class ScenePanel
{
public:
    ScenePanel();
    ~ScenePanel();

    bool init();
    void shutdown();
    void draw_view_menu();
    void handle_shortcuts();
    void reset(bool camera);
    void draw(Scene& scene, UndoManager* undo_manager, bool suppress_drag);

private:
    std::unique_ptr<Renderer> renderer;
    ImGuizmo::OPERATION gizmo_operation = ImGuizmo::TRANSLATE;
    glm::mat4 gizmo_active_matrix = glm::mat4(1.0f);
    bool gizmo_was_using = false;

    glm::i32vec2 gizmo_scale_base_size = glm::i32vec2(1, 1);
    std::vector<glm::i32vec2> gizmo_scale_base_vertices;
    int gizmo_scale_base_thickness = 1;
    float rotation_step = 1.f;
    glm::i32vec3 gizmo_base_position{0};
    glm::vec3 gizmo_base_rotation{0.f};
    ImGuizmo::MOVETYPE gizmo_active_axis_type = ImGuizmo::MT_NONE;
};
