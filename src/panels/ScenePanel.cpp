#include "ScenePanel.h"
#include "render/Renderer.h"
#include "render/SceneRenderData.h"
#include "Widgets.h"
#include "UndoManager.h"
#include "SceneEdit.h"
#include "Colors.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <imgui.h>
#include <IconsLucide.h>
#include <ImGuizmo.h>
#include <glm/gtc/constants.hpp>
#include <glm/ext.hpp>

namespace
{
    constexpr float CAMERA_ZOOM_MIN = 10.0f;
    constexpr float CAMERA_ZOOM_MAX = 500.0f;
    constexpr float CAMERA_ROTATION_SENSITIVITY = 0.005f;

    void draw_gizmo_text(
        const ImVec2& text_pos,
        ImGuizmo::MOVETYPE active_move_type,
        ImGuizmo::OPERATION operation,
        const glm::vec3& prev_values,
        const glm::vec3& current_values)
    {
        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        ImU32 color_x = ImGui::GetColorU32(Colors::Axis[0]);
        ImU32 color_y = ImGui::GetColorU32(Colors::Axis[1]);
        ImU32 color_z = ImGui::GetColorU32(Colors::Axis[2]);
        ImU32 color_white = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

        ImU32 axis_colors[3] = { color_x, color_y, color_z };

        bool axis_active[3] = { false, false, false };

        if (active_move_type != ImGuizmo::MT_NONE)
        {
            if (operation == ImGuizmo::TRANSLATE)
            {
                if (active_move_type == ImGuizmo::MT_MOVE_X) axis_active[0] = true;
                else if (active_move_type == ImGuizmo::MT_MOVE_Y) axis_active[1] = true;
                else if (active_move_type == ImGuizmo::MT_MOVE_Z) axis_active[2] = true;
                else if (active_move_type == ImGuizmo::MT_MOVE_YZ) { axis_active[1] = axis_active[2] = true; }
                else if (active_move_type == ImGuizmo::MT_MOVE_ZX) { axis_active[2] = axis_active[0] = true; }
                else if (active_move_type == ImGuizmo::MT_MOVE_XY) { axis_active[0] = axis_active[1] = true; }
                else if (active_move_type == ImGuizmo::MT_MOVE_SCREEN) { axis_active[0] = axis_active[1] = axis_active[2] = true; }
            }
            else if (operation == ImGuizmo::ROTATE)
            {
                if (active_move_type == ImGuizmo::MT_ROTATE_X) axis_active[0] = true;
                else if (active_move_type == ImGuizmo::MT_ROTATE_Y) axis_active[1] = true;
                else if (active_move_type == ImGuizmo::MT_ROTATE_Z) axis_active[2] = true;
                else if (active_move_type == ImGuizmo::MT_ROTATE_SCREEN) { axis_active[0] = axis_active[1] = axis_active[2] = true; }
            }
        }

        std::vector<std::string> axis_texts;
        for (int i = 0; i < 3; ++i)
        {
            char val_str[32];

            if (operation == ImGuizmo::TRANSLATE && axis_active[i])
                std::snprintf(val_str, sizeof(val_str), "%.0f" ICON_LC_CHEVRONS_RIGHT "%.0f", prev_values[i], current_values[i]);
            else if (operation == ImGuizmo::ROTATE)
                std::snprintf(val_str, sizeof(val_str), "%.1f" ICON_LC_CHEVRONS_RIGHT "%.1f", prev_values[i], current_values[i]);
            else
                std::snprintf(val_str, sizeof(val_str), "%.0f", current_values[i]);
            axis_texts.push_back(val_str);
        }

        char full_text[256];
        std::snprintf(full_text, sizeof(full_text), "%s  %s  %s",
                      axis_texts[0].c_str(), axis_texts[1].c_str(), axis_texts[2].c_str());
        ImVec2 full_size = ImGui::CalcTextSize(full_text);

        draw_list->AddRectFilled(
            ImVec2(text_pos.x - 4.0f, text_pos.y - 2.0f),
            ImVec2(text_pos.x + full_size.x + 4.0f, text_pos.y + full_size.y + 2.0f),
            IM_COL32(0, 0, 0, 160), 3.0f);

        ImVec2 cursor = text_pos;
        for (int i = 0; i < 3; ++i)
        {
            ImU32 val_color = color_white;

            if (operation == ImGuizmo::TRANSLATE && axis_active[i])
                val_color = axis_colors[i];
            else if (operation == ImGuizmo::ROTATE)
                val_color = axis_colors[i];

            draw_list->AddText(cursor, val_color, axis_texts[i].c_str());
            cursor.x += ImGui::CalcTextSize(axis_texts[i].c_str()).x;

            if (i < 2)
            {
                draw_list->AddText(cursor, color_white, "  ");
                cursor.x += ImGui::CalcTextSize("  ").x;
            }
        }
    }

    void draw_scale_text(
        const ImVec2& text_pos,
        ImGuizmo::MOVETYPE active_move_type,
        const glm::i32vec2& base_size,
        int base_thickness,
        const glm::i32vec2& current_size,
        int current_thickness)
    {
        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        ImU32 color_x = ImGui::GetColorU32(Colors::Axis[0]);
        ImU32 color_y = ImGui::GetColorU32(Colors::Axis[1]);
        ImU32 color_z = ImGui::GetColorU32(Colors::Axis[2]);
        ImU32 color_white = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

        ImU32 axis_colors[3] = { color_x, color_y, color_z };

        bool axis_active[3] = { false, false, false };

        if (active_move_type != ImGuizmo::MT_NONE)
        {
            if (active_move_type == ImGuizmo::MT_SCALE_X) axis_active[0] = true;
            else if (active_move_type == ImGuizmo::MT_SCALE_Y) axis_active[1] = true;
            else if (active_move_type == ImGuizmo::MT_SCALE_Z) axis_active[2] = true;
            else if (active_move_type == ImGuizmo::MT_SCALE_XYZ) { axis_active[0] = axis_active[1] = axis_active[2] = true; }
        }

        char full_text[256];
        ImVec2 cursor = text_pos;

        struct AxisInfo {
            int base_val;
            int current_val;
        };

        AxisInfo axes[3] = {
            { base_size.x, current_size.x },
            { base_size.y, current_size.y },
            { base_thickness, current_thickness }
        };

        std::vector<std::string> axis_texts;
        for (int i = 0; i < 3; ++i)
        {
            char size_str[32];
            if (axis_active[i])
                std::snprintf(size_str, sizeof(size_str), "%d" ICON_LC_CHEVRONS_RIGHT "%d", axes[i].base_val, axes[i].current_val);
            else
                std::snprintf(size_str, sizeof(size_str), "%d", axes[i].current_val);
            axis_texts.push_back(size_str);
        }

        std::snprintf(full_text, sizeof(full_text), "%s  %s  %s",
                      axis_texts[0].c_str(), axis_texts[1].c_str(), axis_texts[2].c_str());
        ImVec2 full_size = ImGui::CalcTextSize(full_text);

        draw_list->AddRectFilled(
            ImVec2(text_pos.x - 4.0f, text_pos.y - 2.0f),
            ImVec2(text_pos.x + full_size.x + 4.0f, text_pos.y + full_size.y + 2.0f),
            IM_COL32(0, 0, 0, 160), 3.0f);

        cursor = text_pos;
        for (int i = 0; i < 3; ++i)
        {
            ImU32 val_color = axis_active[i] ? axis_colors[i] : color_white;
            draw_list->AddText(cursor, val_color, axis_texts[i].c_str());
            cursor.x += ImGui::CalcTextSize(axis_texts[i].c_str()).x;

            if (i < 2)
            {
                draw_list->AddText(cursor, color_white, "  ");
                cursor.x += ImGui::CalcTextSize("  ").x;
            }
        }
    }

    bool find_selected_with_parent_transform(
        Group& group,
        const glm::mat4& parent_transform,
        SceneNode*& out_node,
        glm::mat4& out_parent_transform,
        int& count)
    {
        for (auto& child : group.children)
        {
            if (!child || !child->visible) continue;

            if (child->selected)
            {
                out_node = child.get();
                out_parent_transform = parent_transform;
                ++count;
            }

            if (child->is_group())
            {
                glm::mat4 group_transform = parent_transform * render::build_node_transform(*child);
                find_selected_with_parent_transform(
                    *static_cast<Group*>(child.get()), group_transform, out_node, out_parent_transform, count);
            }
        }
        return count == 1;
    }
}

ScenePanel::ScenePanel() = default;

ScenePanel::~ScenePanel()
{
    shutdown();
}

bool ScenePanel::init()
{
    if (!renderer)
        renderer = std::make_unique<Renderer>();

    auto& style = ImGuizmo::GetStyle();
    style.RotationLineThickness = 3.f;
    ImGuizmo::SetGizmoSizeClipSpace(.12f);
    for (int i=0; i<3; ++i)
    {
        style.Colors[ImGuizmo::DIRECTION_X+i] = Colors::Axis[i];
        auto& plane = style.Colors[ImGuizmo::PLANE_X+i];
        plane = Colors::Axis[i];
        plane.w = .38f;
    }
    return renderer->init();
}

void ScenePanel::shutdown()
{
    if (!renderer)
        return;

    renderer->shutdown();
    renderer.reset();
}

void ScenePanel::handle_shortcuts()
{
    if (ImGui::GetIO().KeyCtrl) return;
    if (ImGui::IsKeyPressed(ImGuiKey_G)) gizmo_operation = ImGuizmo::TRANSLATE;
    if (ImGui::IsKeyPressed(ImGuiKey_R)) gizmo_operation = ImGuizmo::ROTATE;
    if (ImGui::IsKeyPressed(ImGuiKey_S)) gizmo_operation = ImGuizmo::SCALE;
}

void ScenePanel::draw(Scene& scene, UndoManager* undo_manager, bool suppress_drag)
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    bool visible = ImGui::Begin(ICON_LC_GLOBE " Scene###ScenePanel");
    ImGui::PopStyleVar();
    if (!visible) { ImGui::End(); return; }

    ImVec2 viewport_size = ImGui::GetContentRegionAvail();
    int viewport_width  = std::max(1, static_cast<int>(viewport_size.x));
    int viewport_height = std::max(1, static_cast<int>(viewport_size.y));

    if (renderer)
    {
        const auto scale = ImGui::GetWindowViewport()->FramebufferScale;
        renderer->pixel_scale = std::max(1.f, scale.x);
        renderer->render(scene, std::max(1, int(viewport_width*scale.x)),
                         std::max(1, int(viewport_height*scale.y)));
    }

    if (renderer && renderer->get_texture_id() != 0)
    {
        ImGui::Image(
            renderer->get_texture_id(),
            ImVec2(static_cast<float>(viewport_width), static_cast<float>(viewport_height)),
            ImVec2(0.0f, 1.0f),
            ImVec2(1.0f, 0.0f));

        const ImVec2 image_min = ImGui::GetItemRectMin();
        const bool is_hovered = ImGui::IsItemHovered();

        const float toolbar_padding = std::round(ImGui::GetFontSize() * .23f);
        const float button_size = ImGui::GetFrameHeight()+2.f;
        const float button_spacing = ImGui::GetStyle().ItemInnerSpacing.x;
        ImGui::PushStyleVarX(ImGuiStyleVar_ItemSpacing,button_spacing);
        const int button_count = 3;
        const float toolbar_width  = button_count * button_size + (button_count - 1) * button_spacing + toolbar_padding * 2.0f;
        const float toolbar_height = button_size + toolbar_padding * 2.0f;

        ImVec2 toolbar_min(image_min.x + 8.0f, image_min.y + 8.0f);
        ImVec2 toolbar_max(toolbar_min.x + toolbar_width, toolbar_min.y + toolbar_height);

        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        draw_list->AddRectFilled(toolbar_min, toolbar_max, ImGui::GetColorU32(ImGuiCol_WindowBg, 0.85f), 6.0f);
        draw_list->AddRect(toolbar_min, toolbar_max, ImGui::GetColorU32(ImGuiCol_Border), 6.0f);

        ImGui::SetCursorScreenPos(ImVec2(toolbar_min.x + toolbar_padding, toolbar_min.y + toolbar_padding));
        ImGui::BeginGroup();

        const ImVec4 button_color_active = ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive);
        const ImVec4 button_color = ImGui::GetStyleColorVec4(ImGuiCol_Button);

        ImGui::PushStyleColor(ImGuiCol_Button, gizmo_operation == ImGuizmo::TRANSLATE ? button_color_active : button_color);
        if (ImGui::Button(ICON_LC_MOVE_3D, ImVec2(button_size, button_size))) gizmo_operation = ImGuizmo::TRANSLATE;
        ImGui::PopStyleColor();
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, gizmo_operation == ImGuizmo::ROTATE ? button_color_active : button_color);
        if (ImGui::Button(ICON_LC_ROTATE_3D, ImVec2(button_size, button_size))) gizmo_operation = ImGuizmo::ROTATE;
        ImGui::PopStyleColor();
        ImGui::SameLine();

        ImGui::PushStyleColor(ImGuiCol_Button, gizmo_operation == ImGuizmo::SCALE ? button_color_active : button_color);
        if (ImGui::Button(ICON_LC_SCALE_3D, ImVec2(button_size, button_size))) gizmo_operation = ImGuizmo::SCALE;
        ImGui::PopStyleColor();

        ImGui::EndGroup();
        ImGui::PopStyleVar();

        const bool mouse_over_toolbar = ImGui::IsMouseHoveringRect(toolbar_min, toolbar_max);

        SceneNode* selected_node = nullptr;
        glm::mat4 parent_transform(1.0f);
        int selected_count = 0;
        if (!find_selected_with_parent_transform(scene.root, glm::mat4(1.0f), selected_node, parent_transform, selected_count))
            selected_node = nullptr;
        if (selected_node && selected_node->is_group() && gizmo_operation == ImGuizmo::SCALE)
            selected_node = nullptr;

        bool gizmo_used_this_frame = false;

        if (selected_node && !suppress_drag)
        {
            ImGuizmo::SetOrthographic(false);
            ImGuizmo::SetDrawlist();
            ImGuizmo::SetRect(image_min.x, image_min.y,
                            static_cast<float>(viewport_width), static_cast<float>(viewport_height));

            Camera& camera = renderer->get_camera();
            glm::mat4 view = camera.get_view_matrix();
            glm::mat4 projection = camera.get_projection_matrix(float(viewport_width) / float(viewport_height));

            if (!gizmo_was_using)
            {
                gizmo_active_matrix = parent_transform * render::build_node_transform(*selected_node);
            }

            float snap_translate[3] = { 1.0f, 1.0f, 1.0f };
            float snap_rotate[3] = { rotation_step, rotation_step, rotation_step };
            const float* snap_values = nullptr;
            if (gizmo_operation == ImGuizmo::TRANSLATE) snap_values = snap_translate;
            else if (gizmo_operation == ImGuizmo::ROTATE && rotation_step > 0) snap_values = snap_rotate;

            ImGuizmo::MODE gizmo_mode = (gizmo_operation == ImGuizmo::SCALE) ? ImGuizmo::LOCAL : ImGuizmo::WORLD;

            ImGuizmo::Manipulate(
                glm::value_ptr(view), glm::value_ptr(projection),
                gizmo_operation, gizmo_mode, glm::value_ptr(gizmo_active_matrix),
                nullptr, snap_values);

            if (ImGuizmo::IsUsing())
            {
                if (!gizmo_was_using)
                {
                    if (undo_manager)
                        undo_manager->capture_snapshot(scene);

                    gizmo_base_position = selected_node->position;
                    gizmo_base_rotation = edit::degrees_near(selected_node->rotation, glm::vec3(0.f));
                    gizmo_active_axis_type = ImGuizmo::GetActiveMoveType();

                    if (selected_node->is_item())
                    {
                        Item* item_for_snapshot = static_cast<Item*>(selected_node);
                        gizmo_scale_base_thickness = item_for_snapshot->thickness;
                        gizmo_scale_base_vertices  = item_for_snapshot->vertices;

                        gizmo_scale_base_size = edit::contour_size(gizmo_scale_base_vertices);
                    }
                }

                if (gizmo_operation == ImGuizmo::TRANSLATE)
                    edit::translate_from_world(*selected_node, parent_transform, gizmo_active_matrix);
                else if (gizmo_operation == ImGuizmo::ROTATE)
                    edit::rotate_from_world(*selected_node, parent_transform, gizmo_active_matrix);

                glm::i32vec2 size = gizmo_scale_base_size;
                if (gizmo_operation == ImGuizmo::SCALE && selected_node->is_item())
                {
                    glm::vec3 s;
                    for (int i=0; i<3; ++i) s[i]=glm::length(glm::vec3(gizmo_active_matrix[i]));
                    auto& item = static_cast<Item&>(*selected_node);
                    item.thickness = std::clamp(int(std::lround(gizmo_scale_base_thickness*s[2])),
                                                gizmo_scale_base_thickness == 0 ? 0 : 1, 10000000);
                    for (int axis = 0; axis < 2; ++axis)
                        size[axis] = std::clamp(int(std::lround(gizmo_scale_base_size[axis]*s[axis])), 1, 10000000);
                    item.vertices = gizmo_scale_base_vertices;
                    edit::rescale(item.vertices, gizmo_scale_base_size, size);
                }
                glm::vec4 clip = projection * view * gizmo_active_matrix[3];
                if (clip.w > 0)
                {
                    ImVec2 pos(image_min.x + (.5f + .5f*clip.x/clip.w)*viewport_width + 16,
                               image_min.y + (.5f - .5f*clip.y/clip.w)*viewport_height - 28);
                    if (gizmo_operation == ImGuizmo::TRANSLATE)
                        draw_gizmo_text(pos, gizmo_active_axis_type, gizmo_operation, glm::vec3(gizmo_base_position), glm::vec3(selected_node->position));
                    else if (gizmo_operation == ImGuizmo::ROTATE)
                        draw_gizmo_text(pos, gizmo_active_axis_type, gizmo_operation, gizmo_base_rotation,
                                        edit::degrees_near(selected_node->rotation, gizmo_base_rotation));
                    else if (selected_node->is_item())
                        draw_scale_text(pos, gizmo_active_axis_type, gizmo_scale_base_size, gizmo_scale_base_thickness,
                                        size, static_cast<Item*>(selected_node)->thickness);
                }
                gizmo_used_this_frame = true;
            }
        }
        gizmo_was_using = gizmo_used_this_frame;
        if (!gizmo_used_this_frame)
            gizmo_scale_base_vertices.clear();

        const bool gizmo_blocking_input = suppress_drag || (selected_node && (ImGuizmo::IsOver() || ImGuizmo::IsUsing()));

        if (is_hovered && !gizmo_blocking_input && !mouse_over_toolbar && ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f))
        {
            ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Right);

            Camera& camera = renderer->get_camera();
            camera.yaw -= delta.x * CAMERA_ROTATION_SENSITIVITY;
            camera.pitch += delta.y * CAMERA_ROTATION_SENSITIVITY;

            const float pi_2 = glm::pi<float>() / 2.0f;
            camera.pitch = std::clamp(camera.pitch, -pi_2 + 0.1f, pi_2 - 0.1f);

            ImGui::ResetMouseDragDelta(ImGuiMouseButton_Right);
        }

        if (is_hovered && !gizmo_blocking_input && !mouse_over_toolbar && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f))
        {
            ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Middle);
            Camera& camera = renderer->get_camera();

            auto forward = camera.get_forward();
            float len_fwd = glm::length(forward);
            if (len_fwd > 0.0f) forward /= len_fwd;

            glm::vec3 world_up(0.0f, 0.0f, 1.0f);
            glm::vec3 right = glm::cross(forward, world_up);
            float len_right = glm::length(right);
            if (len_right < 0.001f)
                right = glm::vec3(1.0f, 0.0f, 0.0f);
            else
                right /= len_right;
            glm::vec3 up = glm::cross(right, forward);

            const float units_per_pixel = 2.f * camera.distance *
                std::tan(glm::radians(camera.fov)*.5f) / viewport_height;
            camera.target += (-right * delta.x + up * delta.y) * units_per_pixel;

            ImGui::ResetMouseDragDelta(ImGuiMouseButton_Middle);
        }

        if (is_hovered && !mouse_over_toolbar && ImGui::GetIO().MouseWheel != 0.0f)
        {
            Camera& camera = renderer->get_camera();

            float zoom_speed = std::max(1.0f, camera.distance * 0.05f);
            camera.distance -= ImGui::GetIO().MouseWheel * zoom_speed;
            camera.distance = std::clamp(camera.distance, CAMERA_ZOOM_MIN, CAMERA_ZOOM_MAX);
        }

        if (is_hovered && !gizmo_blocking_input && !mouse_over_toolbar && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            ImVec2 mouse_pos = ImGui::GetMousePos();
            ImVec2 viewport_pos = image_min;

            float pixel_x = mouse_pos.x - viewport_pos.x;
            float pixel_y = mouse_pos.y - viewport_pos.y;

            float norm_x = pixel_x / viewport_width;
            float norm_y = pixel_y / viewport_height;

            float ndc_x = norm_x * 2.0f - 1.0f;
            float ndc_y = -(norm_y * 2.0f - 1.0f);

            Camera& camera = renderer->get_camera();
            glm::mat4 view = camera.get_view_matrix();
            glm::mat4 projection = camera.get_projection_matrix(float(viewport_width) / float(viewport_height));
            glm::mat4 inv_projection = glm::inverse(projection);
            glm::mat4 inv_view = glm::inverse(view);

            glm::vec4 ray_clip(ndc_x, ndc_y, -1.0f, 1.0f);
            glm::vec4 ray_eye = inv_projection * ray_clip;
            ray_eye = glm::vec4(ray_eye.x, ray_eye.y, -1.0f, 0.0f);

            glm::vec3 ray_world = glm::normalize(glm::vec3(inv_view * ray_eye));
            glm::vec3 ray_origin = camera.get_eye_position();

            const Item* picked_item = renderer->pick_item(scene, ray_origin, ray_world);
            SceneNode* closest_node = picked_item ? const_cast<Item*>(picked_item) : nullptr;

            bool ctrl_pressed = ImGui::GetIO().KeyCtrl;

            if (!ctrl_pressed) edit::clear_selection(scene.root);
            if (closest_node && (!ctrl_pressed || edit::can_extend_selection(scene.root, *closest_node)))
                closest_node->selected = !closest_node->selected;
        }
    }
    else
    {
        ImGui::TextDisabled("Viewport is not ready");
    }

    ImGui::End();
}

void ScenePanel::draw_view_menu()
{
    if (!renderer) return;
    ImGui::MenuItem("Ground grid", nullptr, &renderer->grid_visible);
    if (ImGui::BeginMenu("Grid spacing"))
    {
        for (int n : {1, 2, 4, 8, 16, 32})
            if (ImGui::MenuItem(std::to_string(n).c_str(), nullptr, renderer->grid_cell_size == n))
                renderer->grid_cell_size = float(n);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Rotation snap"))
    {
        for (int step : {0, 1, 5, 15, 45, 90})
        {
            const std::string label = step ? std::to_string(step) + u8"°" : "Off";
            if (ImGui::MenuItem(label.c_str(), nullptr, rotation_step == step))
                rotation_step = float(step);
        }
        ImGui::EndMenu();
    }
    bool aa = renderer->requested_samples == 4;
    if (ImGui::MenuItem("MSAA 4x", nullptr, &aa)) renderer->requested_samples = aa ? 4 : 1;
    if (aa && renderer->sample_count() < 4) ImGui::TextDisabled("GPU fallback: 1x");
    if (ImGui::MenuItem("Reset camera")) renderer->get_camera() = Camera{};
}

void ScenePanel::reset(bool camera)
{
    gizmo_was_using = false;
    gizmo_scale_base_vertices.clear();
    if (camera && renderer) renderer->get_camera() = Camera{};
}
