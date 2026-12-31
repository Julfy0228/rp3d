#pragma once

#include <vector>
#include <string>
#include <functional>
#include <glm/vec2.hpp>
#include <imgui.h>

namespace Widgets
{
    struct ContourView
    {
        glm::vec2 center{4,4};
        float zoom = 0;
        int dragged = -1;
        glm::i32vec2 target{1,1};
        std::vector<glm::i32vec2> original;
        std::vector<glm::i32vec2> previous;
        void end_gesture() { dragged = -1; original.clear(); }
    };

    void ContourEdit(ContourView& view, std::vector<glm::i32vec2>& points, const std::function<void()>& before_change);

    struct SceneTreeNodeFlags
    {
        bool is_group = false;
        bool is_selected = false;
        bool is_renaming = false;
        bool visible = true;
    };

    struct SceneTreeNodeOutput
    {
        bool visibility_toggled = false;
        bool open_toggled = false;
        bool clicked = false;
        bool right_clicked = false;
        bool name_double_clicked = false;
        bool rename_submitted = false;
    };

    SceneTreeNodeOutput SceneTreeNode(
        const char* str_id,
        SceneTreeNodeFlags flags,
        int child_count,
        const char* icon,
        std::string& name
    );
}
