#pragma once

#include <Scene.h>

#include <glm/glm.hpp>

#include <vector>
#include "Widgets.h"
#include <unordered_map>

class UndoManager;

class PropertiesPanel
{
private:
    void collect_selected_roots(SceneNode* node, std::vector<SceneNode*>& selected_nodes, bool ancestor_selected);
    glm::i32vec3 compute_selection_center(const std::vector<SceneNode*>& selected_roots) const;
    std::unordered_map<int, Widgets::ContourView> views;
    glm::vec3 rotation_degrees{0.f};
    int active_id = -1;

public:
    void reset() { views.clear(); active_id=-1; }
    void draw(Scene& scene, UndoManager* undo_manager);
};
