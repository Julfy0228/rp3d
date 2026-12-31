#include "Project.h"
#include "SceneEdit.h"
#include "UndoManager.h"
#include "render/MeshBuilder.h"
#include <iostream>
#include <chrono>
#include <fstream>
#include <set>
#include <array>
#include <stdexcept>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void mesh(const Item& item, size_t count, double area)
{
    std::vector<render::MeshVertex> v;
    std::vector<unsigned> idx;
    glm::vec3 pivot;
    CHECK(render::build_item_mesh(item,v,idx,pivot) == (count > 0));
    std::cout << "Triangles: " << idx.size()/3 << " expected " << count << std::endl;
    CHECK(idx.size() == 3*count);
    double total = 0;
    using Point = std::array<float,3>;
    std::set<std::array<Point,3>> unique;
    for (size_t i=0; i<idx.size(); i+=3)
    {
        auto a=v.at(idx[i]), b=v.at(idx[i+1]), c=v.at(idx[i+2]);
        auto n=glm::cross(b.position-a.position,c.position-a.position);
        CHECK(glm::length(n)>0 && glm::dot(glm::normalize(n),a.normal) > .9999f);
        if (item.thickness>0 && std::abs(n.z)>0) CHECK(n.z*a.position.z>0);
        total+=.5*glm::length(n);
        auto xyz=[](glm::vec3 p){return Point{p.x,p.y,p.z};};
        std::array<Point,3> t{xyz(a.position),xyz(b.position),xyz(c.position)};
        std::sort(t.begin(),t.end());
        CHECK(unique.insert(t).second);
    }
    CHECK(std::abs(total-area)<.001);
}

int main() try
{
    const auto parent_matrix = glm::translate(glm::mat4(1.f), glm::vec3(3,-1,2))
                             * glm::mat4_cast(edit::from_degrees({15,32,28}));
    for (float y : {-90.f, 89.f, 90.f, 91.f, 120.f})
    {
        Item node;
        glm::vec3 degrees{15,y,35};
        node.rotation = edit::from_degrees(degrees);
        auto original = node.rotation;
        auto legacy = glm::rotate(glm::mat4(1.f),glm::radians(35.f),glm::vec3(0,0,1));
        legacy = glm::rotate(legacy,glm::radians(y),glm::vec3(0,1,0));
        legacy = glm::rotate(legacy,glm::radians(15.f),glm::vec3(1,0,0));
        for (int i=0; i<3; ++i) CHECK(glm::length(legacy[i]-glm::mat4_cast(original)[i]) < 1e-5f);
        CHECK(glm::length(edit::degrees_near(original,degrees)-degrees) < .001f);
        auto translated = parent_matrix * glm::translate(glm::mat4(1.f),glm::vec3(-2,3,7)) * legacy;
        edit::translate_from_world(node,parent_matrix,translated);
        CHECK(node.position==glm::ivec3(-2,3,7) && node.rotation==original);
        auto target = edit::from_degrees({25.5f,y,-16.2f});
        edit::rotate_from_world(node,parent_matrix,parent_matrix*glm::mat4_cast(target));
        CHECK(node.position==glm::ivec3(-2,3,7));
        CHECK(std::abs(glm::dot(node.rotation,target))>.999999f);
        auto display = edit::degrees_near(node.rotation,glm::vec3(0.f));
        CHECK(std::abs(glm::dot(edit::from_degrees(display),target))>.999999f);
    }

    Item a;
    mesh(a,12,384);
    std::reverse(a.vertices.begin(),a.vertices.end());
    mesh(a,12,384);
    a.vertices.push_back(a.vertices.back());
    mesh(a,12,384);
    a.thickness=0;
    mesh(a,2,64);
    a.thickness=8;
    a.vertices={{0,0},{8,0},{8,4},{4,4},{4,8},{0,8}};
    mesh(a,20,352);
    a.vertices={{0,0},{8,8},{0,8},{8,0}};
    mesh(a,16,64+8*(16+16*std::sqrt(2.0)));
    a.vertices={{0,0},{4,0},{8,0}};
    mesh(a,0,0);
    a.vertices={{-3,1},{5,1},{5,9},{-3,9}};
    CHECK(edit::contour_size(a.vertices)==glm::i32vec2(8));
    auto original=a.vertices;
    edit::rescale(a.vertices,{8,8},{12,8});
    CHECK(a.vertices[1].x==9);
    a.vertices=original;
    edit::rescale(a.vertices,{8,8},{8,8});
    CHECK(a.vertices==original);

    Scene s;
    auto parent=s.create_node<Group>();
    auto child=s.create_node<Item>(parent.get());
    child->name=u8"Кирка \"A\"";
    child->position={4,-2,9};
    child->rotation=edit::from_degrees({-5,0,23});
    child->visible=false;
    child->color={3,44,55,66};
    child->selected=true;
    UndoManager history;
    history.mark_saved(s);
    history.begin_edit(s);
    child->thickness=4;
    history.begin_edit(s);
    child->thickness=6;
    CHECK(history.commit_edit(s) && history.modified());
    CHECK(history.undo(s) && !history.modified() && !history.can_undo());
    CHECK(static_cast<Item*>(edit::find(s.root,2))->thickness==8);
    history.capture_snapshot(s);
    CHECK(!edit::move_nodes(s,*s.root.children[0],static_cast<Group&>(*s.root.children[0]),0));
    CHECK(!history.commit_edit(s) && history.can_redo());
    CHECK(history.redo(s) && history.modified());
    history.capture_snapshot(s);
    edit::find(s.root,2)->name="test";
    CHECK(history.cancel_edit(s) && edit::find(s.root,2)->name==child->name);
    CHECK(edit::move_nodes(s,*edit::find(s.root,2),s.root,1));
    CHECK(edit::move_nodes(s,*edit::find(s.root,2),static_cast<Group&>(*s.root.children[0]),0));

    namespace fs=std::filesystem;
    auto path=fs::temp_directory_path() / fs::u8path(u8"тест rp3d "+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".rp3d");
    std::string error;
    CHECK(project::save(s,path,error));
    Scene next;
    CHECK(project::load(next,path,error));
    auto* n=static_cast<Item*>(edit::find(next.root,2));
    CHECK(n && n->name==child->name && n->position==child->position && n->rotation==child->rotation);
    CHECK(!n->visible && !n->selected && n->color==child->color && n->thickness==6);
    CHECK(n->vertices==child->vertices && next.next_id==3);
    CHECK(project::save(next,path,error));
    n->id=1;
    CHECK(!project::save(next,path,error));
    CHECK(project::load(next,path,error));
    std::ofstream(path)<<"RP3D 1\n1\ngroup 2 \"old\" 1 4 5 6 15 90 35 0\n";
    CHECK(project::load(next,path,error));
    CHECK(edit::find(next.root,2)->rotation==edit::from_degrees({15,90,35}));
    for(auto invalid:{"RP3D 2\n1\ngroup 2 \"zero\" 1 0 0 0 0 0 0 0 0","RP3D 9\n0","RP3D 1\n1\nitem 3","RP3D 1\n-1","RP3D 1\n0 extra"})
    {
        std::ofstream(path)<<invalid;
        CHECK(!project::load(next,path,error) && !error.empty() && edit::find(next.root,2));
    }
    fs::remove(path);
    std::cout << "All tests passed\n";
    return 0;
}
catch (const std::exception& e) { std::cerr<<e.what()<<std::endl; return 1; }
