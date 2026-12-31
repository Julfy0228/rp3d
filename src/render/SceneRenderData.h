#pragma once

#include "render/Renderer.h"

#include <vector>

namespace render
{
    void collect_items(const Group& group, const glm::mat4& parent_transform, std::vector<Renderer::ItemRenderData>& items, bool ancestor_selected = false);

    glm::mat4 build_node_transform(const SceneNode& node);

}
