#pragma once

#include "Scene.h"

#include <cstdint>
#include <vector>

namespace render
{
    struct MeshVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
    };

    std::uint64_t compute_item_mesh_signature(const Item& item);
    glm::vec3 compute_item_pivot(const Item& item);
    bool build_item_mesh(
        const Item& item,
        std::vector<MeshVertex>& vertices,
        std::vector<unsigned int>& indices,
        glm::vec3& pivot);
}
