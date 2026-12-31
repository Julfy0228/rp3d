#include "render/Renderer.h"
#include "render/SceneRenderData.h"
#include "render/Shaders.h"
#include <Colors.h>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <unordered_set>

bool Renderer::init()
{
    glEnable(GL_DEPTH_TEST);
    bool ok = render::load_shader_program("assets/shaders/scene.vert", "assets/shaders/scene.frag", shader_program);
    ok &= render::load_shader_program("assets/shaders/grid.vert",  "assets/shaders/grid.frag",  grid_shader_program);
    ok &= render::load_shader_program("assets/shaders/selection_mask.vert", "assets/shaders/selection_mask.frag", selection_mask_shader);
    ok &= render::load_shader_program("assets/shaders/fullscreen.vert", "assets/shaders/outline_composite.frag", outline_composite_shader);
    glGenVertexArrays(1, &fullscreen_vao);
    return ok;
}

void Renderer::shutdown()
{
    mesh_cache.clear();
    scene_target.destroy();
    mask_target.destroy();
    glDeleteVertexArrays(1, &fullscreen_vao);
    fullscreen_vao = 0;
    for (GLuint* p : {&shader_program, &selection_mask_shader, &outline_composite_shader, &grid_shader_program})
    {
        if (*p) glDeleteProgram(*p);
        *p = 0;
    }
    width = height = 0;
}

Renderer::CachedMesh::~CachedMesh()
{
    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ebo) glDeleteBuffers(1, &ebo);
}

void Renderer::CachedMesh::draw()
{
    if (!vao)
    {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), nullptr);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                              reinterpret_cast<void*>(offsetof(MeshVertex, normal)));
    }
    else glBindVertexArray(vao);
    if (dirty)
    {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(MeshVertex), vertices.data(), GL_STATIC_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size()*sizeof(unsigned), indices.data(), GL_STATIC_DRAW);
        dirty = false;
    }
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, nullptr);
}

Renderer::CachedMesh* Renderer::get_cached_item_mesh(const Item& item) const
{
    const auto signature = render::compute_item_mesh_signature(item);
    auto [it, inserted] = mesh_cache.try_emplace(item.id);
    auto& mesh = it->second;
    if (inserted || signature != mesh.signature)
    {
        glm::vec3 pivot;
        mesh.signature = signature;
        render::build_item_mesh(item, mesh.vertices, mesh.indices, pivot);
        mesh.dirty = true;
    }
    return mesh.indices.empty() ? nullptr : &mesh;
}

void Renderer::Target::destroy()
{
    glDeleteFramebuffers(1, &output);
    glDeleteFramebuffers(1, &ms);
    glDeleteTextures(1, &texture);
    glDeleteRenderbuffers(1, &color);
    glDeleteRenderbuffers(1, &depth);
    *this = {};
}

bool Renderer::Target::create(int w, int h, int samples, bool mask)
{
    const GLenum format = mask ? GL_R8 : GL_RGBA8;
    glGenFramebuffers(1, &output);
    glBindFramebuffer(GL_FRAMEBUFFER, output);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, mask ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;

    auto attach = [&](GLuint& buffer, GLenum storage, GLenum attachment) {
        glGenRenderbuffers(1, &buffer);
        glBindRenderbuffer(GL_RENDERBUFFER, buffer);
        if (samples > 1) glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, storage, w, h);
        else glRenderbufferStorage(GL_RENDERBUFFER, storage, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, buffer);
    };
    if (samples > 1)
    {
        glGenFramebuffers(1, &ms);
        glBindFramebuffer(GL_FRAMEBUFFER, ms);
        attach(color, format, GL_COLOR_ATTACHMENT0);
    }
    // A union of white silhouettes does not need its own depth buffer.
    if (!mask) attach(depth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void Renderer::Target::resolve(int w, int h) const
{
    if (!ms) return;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, ms);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, output);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

bool Renderer::ensure_viewport_resources(int w, int h)
{
    if (w <= 0 || h <= 0) return false;
    if (width == w && height == h && allocated_request == requested_samples && scene_target.output)
        return true;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &limit);
    int samples = requested_samples == 4 && limit >= 4 ? 4 : 1;
    for (;;)
    {
        scene_target.destroy();
        mask_target.destroy();
        if (scene_target.create(w, h, samples, false) && mask_target.create(w, h, samples, true))
        {
            glBindFramebuffer(GL_FRAMEBUFFER, scene_target.fbo());
            GLint actual = 0;
            glGetIntegerv(GL_SAMPLES, &actual);
            actual_samples = std::max(actual, 1);
            if (allocated_request != requested_samples || samples != actual_samples)
                std::clog << "Viewport MSAA " << actual_samples << "x (requested "
                          << requested_samples << "x)\n";
            allocated_request = requested_samples;
            width = w;
            height = h;
            return true;
        }
        if (samples == 1) break;
        samples = 1;
    }
    scene_target.destroy();
    mask_target.destroy();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    std::cerr << "Failed to allocate viewport buffers\n";
    return false;
}

void Renderer::render_grid(const glm::mat4& view, const glm::mat4& projection)
{
    if (!grid_visible || grid_cell_size <= 0) return;
    GLuint p = grid_shader_program;
    const auto vp = projection * view;
    glUseProgram(p);
    glUniformMatrix4fv(glGetUniformLocation(p,"uVP"), 1, GL_FALSE, glm::value_ptr(vp));
    glUniformMatrix4fv(glGetUniformLocation(p,"uInverseVP"), 1, GL_FALSE, glm::value_ptr(glm::inverse(vp)));
    glUniform3fv(glGetUniformLocation(p,"uEye"), 1, glm::value_ptr(camera.get_eye_position()));
    glUniform1f(glGetUniformLocation(p,"uCellSize"), grid_cell_size);
    glUniform4fv(glGetUniformLocation(p,"uGridColorMinor"), 1, glm::value_ptr(Colors::ViewportGridMinor));
    glUniform4fv(glGetUniformLocation(p,"uGridColorMajor"), 1, glm::value_ptr(Colors::ViewportGridMajor));
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glDepthMask(GL_FALSE);
    glBindVertexArray(fullscreen_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::render_outline_composite()
{
    GLuint p = outline_composite_shader;
    glUseProgram(p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mask_target.texture);
    glUniform1i(glGetUniformLocation(p,"uMaskTexture"), 0);
    glUniform2f(glGetUniformLocation(p,"uTexelSize"), 1.f/width, 1.f/height);
    glUniform1f(glGetUniformLocation(p,"uOutlineWidth"), 2.f*pixel_scale);
    glUniform4f(glGetUniformLocation(p,"uOutlineColor"), 1.f, .61f, .15f, 1.f);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glBindVertexArray(fullscreen_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::render(const Scene& scene, int w, int h)
{
    if (!shader_program || !ensure_viewport_resources(w,h)) return;
    std::vector<ItemRenderData> items;
    render::collect_items(scene.root, glm::mat4(1), items);
    std::unordered_set<int> live;
    for (const auto& data : items) live.insert(data.item->id);
    for (auto it=mesh_cache.begin(); it!=mesh_cache.end();)
        if (!live.count(it->first)) it=mesh_cache.erase(it);
        else ++it;

    const auto view = camera.get_view_matrix();
    const auto projection = camera.get_projection_matrix(float(w)/h);
    auto use = [&](GLuint p) {
        glUseProgram(p);
        glUniformMatrix4fv(glGetUniformLocation(p,"uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(p,"uProjection"), 1, GL_FALSE, glm::value_ptr(projection));
        return glGetUniformLocation(p,"uModel");
    };

    glViewport(0,0,w,h);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_target.fbo());
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glDisable(GL_BLEND);
    glClearColor(.08f,.09f,.12f,1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // The grid is a reference layer and must never obscure a model below Z=0.
    render_grid(view,projection);
    GLuint p = shader_program;
    int model = use(p), color = glGetUniformLocation(p,"uColor");
    glUniform3fv(glGetUniformLocation(p,"uLightDirection"),1,glm::value_ptr(light_direction));
    glUniform3fv(glGetUniformLocation(p,"uLightColor"),1,glm::value_ptr(light_color));
    glUniform3fv(glGetUniformLocation(p,"uAmbientColor"),1,glm::value_ptr(ambient_color));
    glUniform3fv(glGetUniformLocation(p,"uCameraPos"),1,glm::value_ptr(camera.get_eye_position()));
    bool selected = false;
    for (const auto& data : items)
    {
        auto* mesh = get_cached_item_mesh(*data.item);
        if (!mesh) continue;
        selected |= data.selected;
        glUniformMatrix4fv(model,1,GL_FALSE,glm::value_ptr(data.model));
        glUniform4fv(color,1,glm::value_ptr(glm::vec4(data.item->color)/255.f));
        mesh->draw();
    }
    scene_target.resolve(w,h);

    if (selected)
    {
        glBindFramebuffer(GL_FRAMEBUFFER,mask_target.fbo());
        glDisable(GL_DEPTH_TEST);
        glClearColor(0,0,0,0);
        glClear(GL_COLOR_BUFFER_BIT);
        model = use(selection_mask_shader);
        for (const auto& data : items)
        {
            if (!data.selected) continue;
            auto& mesh = mesh_cache.at(data.item->id);
            if (mesh.indices.empty()) continue;
            glUniformMatrix4fv(model,1,GL_FALSE,glm::value_ptr(data.model));
            mesh.draw();
        }
        mask_target.resolve(w,h);
        glBindFramebuffer(GL_FRAMEBUFFER,scene_target.output);
        render_outline_composite();
    }
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
}

namespace
{
    bool ray_triangle_intersect(
        const glm::vec3& orig, const glm::vec3& dir,
        const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2,
        float& out_t)
    {
        constexpr float EPS = 1e-6f;

        glm::vec3 edge1 = v1 - v0;
        glm::vec3 edge2 = v2 - v0;
        glm::vec3 pvec = glm::cross(dir, edge2);
        float det = glm::dot(edge1, pvec);
        if (std::abs(det) < EPS)
            return false;

        float inv_det = 1.0f / det;
        glm::vec3 tvec = orig - v0;
        float u = glm::dot(tvec, pvec) * inv_det;
        if (u < 0.0f || u > 1.0f)
            return false;

        glm::vec3 qvec = glm::cross(tvec, edge1);
        float v = glm::dot(dir, qvec) * inv_det;
        if (v < 0.0f || u + v > 1.0f)
            return false;

        float t = glm::dot(edge2, qvec) * inv_det;
        if (t < EPS)
            return false;

        out_t = t;
        return true;
    }
}

const Item* Renderer::pick_item(const Scene& scene, const glm::vec3& ray_origin, const glm::vec3& ray_dir) const
{
    std::vector<ItemRenderData> items;
    render::collect_items(scene.root, glm::mat4(1.0f), items);

    const Item* closest_item = nullptr;
    float closest_t = 1e30f;

    for (const ItemRenderData& item_data : items)
    {
        if (!item_data.item)
            continue;

        const CachedMesh* mesh = get_cached_item_mesh(*item_data.item);
        if (!mesh || mesh->vertices.empty() || mesh->indices.empty())
            continue;

        glm::mat4 inv_model = glm::inverse(item_data.model);
        glm::vec3 local_origin = glm::vec3(inv_model * glm::vec4(ray_origin, 1.0f));
        glm::vec3 local_dir = glm::mat3(inv_model) * ray_dir;

        for (size_t i = 0; i + 2 < mesh->indices.size(); i += 3)
        {
            const glm::vec3& v0 = mesh->vertices[mesh->indices[i]].position;
            const glm::vec3& v1 = mesh->vertices[mesh->indices[i + 1]].position;
            const glm::vec3& v2 = mesh->vertices[mesh->indices[i + 2]].position;

            float t;
            if (ray_triangle_intersect(local_origin, local_dir, v0, v1, v2, t) && t < closest_t)
            {
                closest_t = t;
                closest_item = item_data.item;
            }
        }
    }

    return closest_item;
}
