#include "render/Renderer.h"
#include <GLFW/glfw3.h>
#include <array>
#include <iostream>
#include <stdexcept>
#include <set>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

namespace
{
constexpr int width = 640, height = 480;
using Pixels = std::vector<std::array<unsigned char, 4>>;
int uploads = 0;
PFNGLBUFFERDATAPROC upload;

void APIENTRY count_upload(GLenum target, GLsizeiptr size, const void* ptr, GLenum usage)
{
    ++uploads;
    upload(target,size,ptr,usage);
}

Pixels frame(Renderer& r, const Scene& scene, int expected)
{
    uploads = 0;
    r.render(scene,width,height);
    CHECK(uploads == expected);
    Pixels pixels(width*height);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(r.get_texture_id()));
    glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    CHECK(glGetError()==GL_NO_ERROR);
    return pixels;
}

int levels(const Pixels& pixels)
{
    std::set<int> reds;
    for (auto v : pixels) reds.insert(v[0]);
    return int(reds.size());
}
}

int main() try
{
    CHECK(glfwInit());
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    auto win=glfwCreateWindow(width,height,"RP3D render test",nullptr,nullptr);
    CHECK(win);
    glfwMakeContextCurrent(win);
    CHECK(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress));
    std::cout << glGetString(GL_RENDERER) << " " << glGetString(GL_VERSION) << std::endl;
    upload=glad_glBufferData;
    glad_glBufferData=count_upload;
    Renderer r;
    CHECK(r.init());
    r.grid_visible=false;
    r.ambient_color=glm::vec3(1);
    r.light_color=glm::vec3(0);
    r.get_camera().distance=26;
    Scene scene;
    auto g=scene.create_node<Group>();
    auto a=scene.create_node<Item>(g.get());
    r.requested_samples=1;
    auto single=frame(r,scene,2);
    CHECK(r.sample_count()==1 && single==frame(r,scene,0));
    r.requested_samples=4;
    auto aa=frame(r,scene,0);
    CHECK(r.sample_count()>=4 && levels(aa)>levels(single));
    g->selected=true;
    auto selected=frame(r,scene,0);
    CHECK(selected!=aa && levels(selected)>levels(aa)+1);
    std::cout<<"Red levels at 1x, 4x, 4x + outline: "<<levels(single)<<" "<<levels(aa)<<" "<<levels(selected)<<std::endl;
    auto b=scene.create_node<Item>(g.get());
    b->position={-8,8,0};
    b->visible=false;
    CHECK(selected==frame(r,scene,0));
    CHECK(r.pick_item(scene,r.get_camera().get_eye_position(),r.get_camera().get_forward())==a.get());
    a->color={100,200,40,255};
    a->position.x=2;
    r.get_camera().yaw+=.2f;
    frame(r,scene,0);
    b->visible=true;
    frame(r,scene,2);
    a->thickness++;
    frame(r,scene,2);
    r.grid_visible=true;
    r.get_camera().pitch=0;
    r.render(scene,210,302);
    scene.root.children.clear();
    frame(r,scene,0);
    r.shutdown();
    CHECK(glGetError()==GL_NO_ERROR);
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
catch (const std::exception& e) { std::cerr<<e.what()<<std::endl; return 1; }
