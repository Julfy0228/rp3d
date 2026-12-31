#include "SceneEdit.h"

namespace edit
{
glm::quat from_degrees(glm::vec3 xyz)
{
    // Match RP3D 1's Rz * Ry * Rx convention.
    return glm::normalize(glm::quat(glm::radians(glm::mod(xyz + 180.f, 360.f) - 180.f)));
}

glm::vec3 degrees_near(glm::quat orientation, glm::vec3 previous)
{
    const glm::dmat3 m = glm::mat3_cast(glm::normalize(glm::dquat(orientation)));
    const double cy = std::hypot(m[0][0], m[0][1]);
    const auto near = [](double angle, double ref) {
        return ref + std::remainder(angle - ref, 360.);
    };
    if (cy < 1e-6)
    {
        // At +/-90 degrees only z - sign(y)*x is observable. Keep the last X.
        const double sign = m[0][2] < 0 ? 1. : -1.;
        const double z = glm::degrees(std::atan2(-m[1][0], m[1][1])) + sign * previous.x;
        return {previous.x, float(near(sign*90., previous.y)), float(near(z, previous.z))};
    }
    glm::dvec3 a = glm::degrees(glm::dvec3(
        std::atan2(m[1][2], m[2][2]), std::atan2(-m[0][2], cy), std::atan2(m[0][1], m[0][0])));
    glm::dvec3 b(a.x+180., 180.-a.y, a.z+180.);
    for (int i=0; i<3; ++i)
    {
        a[i]=near(a[i],previous[i]);
        b[i]=near(b[i],previous[i]);
    }
    glm::dvec3 ref(previous);
    return glm::vec3(glm::distance(a,ref) <= glm::distance(b,ref) ? a : b);
}

void translate_from_world(SceneNode& node, const glm::mat4& parent, const glm::mat4& world)
{
    const auto local = glm::vec3(glm::inverse(parent) * world[3]);
    node.position = glm::ivec3(glm::round(glm::clamp(local,glm::vec3(-1e7f),glm::vec3(1e7f))));
}

void rotate_from_world(SceneNode& node, const glm::mat4& parent, const glm::mat4& world)
{
    // Both frames are rigid transforms. Never decompose scale or round Euler angles here.
    glm::quat local = glm::normalize(glm::inverse(glm::quat_cast(parent)) * glm::quat_cast(world));
    if (glm::dot(local, node.rotation) < 0.f) local = -local;
    if (glm::length(local-node.rotation) > 1e-6f) node.rotation = local;
}

SceneNode* find(Group& root, int id)
{
    if (root.id == id) return &root;
    for (auto& c : root.children)
    {
        if (c->id == id) return c.get();
        if (c->is_group())
            if (auto* hit = find(static_cast<Group&>(*c), id)) return hit;
    }
    return nullptr;
}

Group* parent_of(Group& root, const SceneNode* node)
{
    for (auto& c : root.children)
    {
        if (c.get() == node) return &root;
        if (c->is_group())
            if (auto* p = parent_of(static_cast<Group&>(*c), node)) return p;
    }
    return nullptr;
}

void clear_selection(SceneNode& node)
{
    node.selected = false;
    if (node.is_group())
        for (auto& c : static_cast<Group&>(node).children) clear_selection(*c);
}

bool can_extend_selection(Group& root, const SceneNode& node)
{
    Group* parent = parent_of(root, &node);
    auto visit = [&](auto& self, Group& group) -> bool {
        for (auto& c : group.children)
        {
            if (c->selected && &group != parent) return false;
            if (c->is_group() && !self(self, static_cast<Group&>(*c))) return false;
        }
        return true;
    };
    return parent && visit(visit, root);
}

bool move_nodes(Scene& scene, SceneNode& dragged, Group& destination, size_t index)
{
    auto* source = parent_of(scene.root, &dragged);
    if (!source || index > destination.children.size()) return false;
    std::vector<std::shared_ptr<SceneNode>> moved, kept;
    size_t before = 0;
    for (size_t i = 0; i < source->children.size(); ++i)
    {
        auto& node = source->children[i];
        if ((dragged.selected && node->selected) || node.get() == &dragged)
        {
            if (node->is_group() && find(static_cast<Group&>(*node), destination.id))
                return false;
            if (source == &destination && i < index) ++before;
            moved.push_back(node);
        }
        else kept.push_back(node);
    }
    if (source == &destination)
    {
        kept.insert(kept.begin() + (index - before), moved.begin(), moved.end());
        if (kept == source->children) return false;
    }
    else
    {
        destination.children.insert(destination.children.begin() + index, moved.begin(), moved.end());
    }
    source->children.swap(kept);
    return true;
}

glm::i32vec2 contour_size(const std::vector<glm::i32vec2>& points)
{
    if (points.empty()) return {1,1};
    auto lo = points.front(), hi = lo;
    for (auto p : points) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
    return glm::max(hi - lo, glm::i32vec2(1));
}

void rescale(std::vector<glm::i32vec2>& points, glm::i32vec2 from, glm::i32vec2 to)
{
    if (points.empty() || from.x < 1 || from.y < 1 || from == to) return;
    auto lo = points.front();
    for (auto p : points) lo = glm::min(lo, p);
    for (auto& p : points)
        for (int axis = 0; axis < 2; ++axis)
            p[axis] = lo[axis] + int(std::lround((p[axis] - lo[axis]) * double(to[axis]) / from[axis]));
}
}
