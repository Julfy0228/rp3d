#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <optional>
#include <imgui.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <Scene.h>
#include "MeshBuilder.h"

class Renderer
{
public:
    using MeshVertex = render::MeshVertex;

    struct ItemRenderData
    {
        const Item* item = nullptr;
        glm::mat4 model = glm::mat4(1.0f);
        bool selected = false;
    };

    glm::vec3 ambient_color    = glm::vec3(0.10f, 0.12f, 0.16f);
    glm::vec3 light_direction  = glm::vec3(0.45f, -0.35f, 0.82f);
    glm::vec3 light_color      = glm::vec3(1.00f, 0.96f, 0.90f);

    bool  grid_visible   = true;
    float grid_cell_size = 4.0f;

private:
    struct CachedMesh
    {
        std::uint64_t signature = 0;
        std::vector<MeshVertex> vertices;
        std::vector<unsigned int> indices;
        GLuint vao = 0, vbo = 0, ebo = 0;
        bool dirty = true;
        CachedMesh() = default;
        CachedMesh(const CachedMesh&) = delete;
        CachedMesh& operator=(const CachedMesh&) = delete;
        ~CachedMesh();
        void draw();
    };

    struct Target
    {
        GLuint output = 0, texture = 0, ms = 0, color = 0, depth = 0;
        bool create(int w, int h, int samples, bool mask);
        void destroy();
        void resolve(int w, int h) const;
        GLuint fbo() const { return ms ? ms : output; }
    };
    Target scene_target, mask_target;
    int width = 0, height = 0, allocated_request = 0, actual_samples = 1;
    GLuint shader_program = 0, selection_mask_shader = 0, outline_composite_shader = 0;
    GLuint grid_shader_program = 0, fullscreen_vao = 0;
    Camera camera;
    mutable std::unordered_map<int, CachedMesh> mesh_cache;
    CachedMesh* get_cached_item_mesh(const Item& item) const;
    bool ensure_viewport_resources(int w, int h);
    void render_grid(const glm::mat4& view, const glm::mat4& projection);
    void render_outline_composite();

public:
    int requested_samples = 4;
    int sample_count() const { return actual_samples; }
    float pixel_scale = 1.f;
    bool init();
    void shutdown();
    void render(const Scene& scene, int width, int height);
    ImTextureID get_texture_id() const { return static_cast<ImTextureID>(scene_target.texture); }
    const Item* pick_item(const Scene& scene, const glm::vec3& ray_origin, const glm::vec3& ray_dir) const;

    Camera& get_camera() { return camera; }
    const Camera& get_camera() const { return camera; }
};
