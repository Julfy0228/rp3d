#include "SceneRenderData.h"
#include "MeshBuilder.h"

#include <glm/ext/matrix_transform.hpp>

namespace render
{
    glm::mat4 build_node_transform(const SceneNode& node)
    {
        return glm::translate(glm::mat4(1.f), glm::vec3(node.position)) * glm::mat4_cast(node.rotation);
    }

    void collect_items(const Group& group, const glm::mat4& parent_transform, std::vector<Renderer::ItemRenderData>& items, bool ancestor_selected)
    {
        glm::mat4 group_transform = parent_transform;
        if (group.id != 0)
            group_transform = parent_transform * build_node_transform(group);

        for (const auto& child : group.children)
        {
            if (!child || !child->visible)
                continue;

            if (child->is_group())
            {
                collect_items(*static_cast<const Group*>(child.get()), group_transform, items, ancestor_selected || group.selected);
            }
            else
            {
                Renderer::ItemRenderData item_data;
                item_data.item = static_cast<const Item*>(child.get());
                item_data.selected = ancestor_selected || group.selected || child->selected;
                item_data.model = group_transform * build_node_transform(*child);
                items.push_back(item_data);
            }
        }
    }
}
