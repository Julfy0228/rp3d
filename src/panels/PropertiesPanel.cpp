#include "PropertiesPanel.h"
#include "Widgets.h"
#include "SceneEdit.h"

#include "../UndoManager.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <IconsLucide.h>
#include <Colors.h>

#include <algorithm>

namespace
{
template<class T>
bool drag_axes(const char* label, glm::vec<3,T>& values, ImGuiDataType type,
               float speed, T limit, const char* format, bool stacked)
{
    bool changed = false;
    const T low = -limit;
    ImGui::PushID(label);
    ImGui::BeginGroup();
    if (stacked) ImGui::TextUnformatted(label);
    ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
    for (int i=0; i<3; ++i)
    {
        if (i) ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PushID(i);
        ImGui::SetNextItemColorMarker(ImGui::GetColorU32(Colors::Axis[i]));
        changed |= ImGui::DragScalar("##axis", type, &values[i], speed, &low, &limit, format,
                                     ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopID();
        ImGui::PopItemWidth();
    }
    if (!stacked)
    {
        ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::TextUnformatted(label);
    }
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
}

void PropertiesPanel::collect_selected_roots(SceneNode* node, std::vector<SceneNode*>& selected_nodes, bool ancestor_selected)
{
    if (!node)
        return;

    const bool node_selected = node->selected;
    if (node_selected && !ancestor_selected)
        selected_nodes.push_back(node);

    if (!node->is_group())
        return;

    Group* group = static_cast<Group*>(node);
    for (auto& child : group->children)
        collect_selected_roots(child.get(), selected_nodes, ancestor_selected || node_selected);
}

glm::i32vec3 PropertiesPanel::compute_selection_center(const std::vector<SceneNode*>& selected_roots) const
{
    if (selected_roots.empty())
        return glm::i32vec3(0);

    glm::vec3 sum(0.0f);
    for (SceneNode* node : selected_roots)
        sum += glm::vec3(node->position);

    const glm::vec3 average = sum / static_cast<float>(selected_roots.size());
    return glm::i32vec3(
        static_cast<int>(average.x >= 0.0f ? average.x + 0.5f : average.x - 0.5f),
        static_cast<int>(average.y >= 0.0f ? average.y + 0.5f : average.y - 0.5f),
        static_cast<int>(average.z >= 0.0f ? average.z + 0.5f : average.z - 0.5f));
}

void PropertiesPanel::draw(Scene& scene, UndoManager* history)
{
    if (!ImGui::Begin(ICON_LC_TABLE_PROPERTIES " Properties###PropertiesPanel"))
    {
        ImGui::End();
        return;
    }
    std::vector<SceneNode*> nodes;
    for (auto& child : scene.root.children)
        collect_selected_roots(child.get(), nodes, false);

    const int id = nodes.size()==1 ? nodes.front()->id : -1;
    if (active_id != id)
    {
        if (active_id>=0) views[active_id].end_gesture();
        active_id=id;
        rotation_degrees=glm::vec3(0.f);
    }
    auto before = [&]() { if (history) history->begin_edit(scene); };
    if (nodes.empty()) ImGui::TextDisabled("Select a detail or group");
    else
    {
        ImGui::PushID(id);
        if (nodes.size()>1) ImGui::Text("%d selected",int(nodes.size()));
        ImGui::SeparatorText(ICON_LC_SCAN " Transform");
        const float width = ImGui::GetContentRegionAvail().x;
        const float fields = width - ImGui::CalcTextSize("Thickness").x - ImGui::GetStyle().ItemInnerSpacing.x;
        const bool stacked = fields < 8.f*ImGui::GetFontSize();
        ImGui::PushItemWidth(stacked ? -1.f : fields);
        auto center = compute_selection_center(nodes);
        auto position = center;
        if (drag_axes("Position", position, ImGuiDataType_S32, .1f, 10000000, "%d", stacked))
        {
            before();
            for (auto* node : nodes)
                node->position=glm::clamp(node->position+(position-center),glm::ivec3(-10000000),glm::ivec3(10000000));
        }
        if (nodes.size()==1)
        {
            auto& node=*nodes[0];
            rotation_degrees=edit::degrees_near(node.rotation,rotation_degrees);
            if (drag_axes("Rotation", rotation_degrees, ImGuiDataType_Float, .5f, 36000.f, "%.1f", stacked))
            {
                before();
                node.rotation=edit::from_degrees(rotation_degrees);
            }
            if (node.is_item())
            {
                auto& item=static_cast<Item&>(node);
                int thickness=item.thickness;
                if (stacked) ImGui::TextUnformatted("Thickness");
                if (ImGui::DragInt(stacked ? "##Thickness" : "Thickness",&thickness,.1f,0,10000000,"%d",ImGuiSliderFlags_AlwaysClamp))
                {
                    before();
                    item.thickness=thickness;
                }
                Widgets::ContourEdit(views[id],item.vertices,before);
                ImGui::SeparatorText(ICON_LC_PIPETTE " Color");
                glm::vec4 color=glm::vec4(item.color)/255.f;
                ImGui::SetNextItemWidth(-1);
                if (ImGui::ColorEdit4("##Color",&color.x,ImGuiColorEditFlags_Uint8))
                {
                    before();
                    item.color=glm::u8vec4(color*255.f+.5f);
                }
            }
            else ImGui::TextDisabled("Group: %d children",int(static_cast<Group&>(node).children.size()));
        }
        ImGui::PopItemWidth();
        ImGui::PopID();
    }
    ImGui::End();
}
