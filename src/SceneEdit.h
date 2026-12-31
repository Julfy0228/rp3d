#pragma once
#include "Scene.h"

namespace edit
{
    // Local to the parent. Euler angles are only used by the inspector and legacy files.
    glm::quat from_degrees(glm::vec3 xyz);
    glm::vec3 degrees_near(glm::quat orientation, glm::vec3 previous);
    void translate_from_world(SceneNode& node, const glm::mat4& parent, const glm::mat4& world);
    void rotate_from_world(SceneNode& node, const glm::mat4& parent, const glm::mat4& world);

    SceneNode* find(Group& root, int id);
    Group* parent_of(Group& root, const SceneNode* node);
    void clear_selection(SceneNode& node);
    bool can_extend_selection(Group& root, const SceneNode& node);
    bool move_nodes(Scene& scene, SceneNode& dragged, Group& destination, size_t index);
    glm::i32vec2 contour_size(const std::vector<glm::i32vec2>& points);
    void rescale(std::vector<glm::i32vec2>& points, glm::i32vec2 from, glm::i32vec2 to);
}
