#pragma once

#include "Scene.h"

#include <memory>
#include <optional>
#include <deque>
#include <cstdint>
#include <vector>

class UndoManager
{
public:
    void capture_snapshot(const Scene& scene);
    void begin_edit(const Scene& scene);
    bool commit_edit(const Scene& scene);
    bool cancel_edit(Scene& scene);
    bool editing() const { return pending.has_value(); }
    void mark_saved(const Scene& scene);
    bool modified() const { return pending.has_value() || current != saved; }
    bool undo(Scene& scene);
    bool redo(Scene& scene);
    bool can_undo() const;
    bool can_redo() const;
    void clear();

private:
    struct SnapshotNode
    {
        bool is_group = false;
        int id = 0;
        std::string name;
        bool visible = true;
        bool selected = false;
        glm::i32vec3 position = glm::i32vec3(0);
        glm::quat rotation{1.f, 0.f, 0.f, 0.f};
        std::vector<glm::i32vec2> vertices;
        int thickness = 8;
        glm::u8vec4 color = glm::u8vec4(255);
        std::vector<SnapshotNode> children;
    };

    struct Snapshot
    {
        int next_id = 1;
        SnapshotNode root;
        std::uint64_t revision = 0;
        size_t bytes = 0;
    };

    Snapshot make_snapshot(const Scene& scene) const;
    SnapshotNode make_snapshot_node(const SceneNode& node) const;
    void restore_snapshot(Scene& scene, const Snapshot& snapshot) const;
    std::shared_ptr<SceneNode> restore_snapshot_node(const SnapshotNode& snapshot_node) const;

    static size_t measure(const SnapshotNode& node);
    static bool matches(const SceneNode& node, const SnapshotNode& snapshot);
    void trim();
    std::optional<Snapshot> pending;
    std::deque<Snapshot> undo_stack, redo_stack;
    std::uint64_t current = 0, saved = 0, sequence = 0;
    static constexpr size_t budget = 64u * 1024 * 1024;
};
