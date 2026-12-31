#include "Project.h"
#include "SceneEdit.h"
#include <limits>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace
{
constexpr int maxNodes = 100000;
constexpr int maxDepth = 128;
constexpr int maxValue = 10000000;
constexpr size_t maxBytes = 32 * 1024 * 1024;

void require(bool ok, const char* message = "Invalid or incomplete RP3D project.")
{
    if (!ok) throw std::runtime_error(message);
}

void write_group(std::ostream& out, const Group& group, int depth)
{
    require(depth <= maxDepth, "Too many nested groups.");
    out << group.children.size() << '\n';
    for (const auto& ptr : group.children)
    {
        const auto& n = *ptr;
        out << (n.is_group() ? "group " : "item ") << n.id << ' ' << std::quoted(n.name)
            << ' ' << n.visible;
        const auto& q = n.rotation;
        out << ' ' << n.position.x << ' ' << n.position.y << ' ' << n.position.z
            << ' ' << q.w << ' ' << q.x << ' ' << q.y << ' ' << q.z << ' ';
        if (n.is_group())
            write_group(out, static_cast<const Group&>(n), depth + 1);
        else
        {
            const auto& item = static_cast<const Item&>(n);
            out << item.thickness;
            for (int i = 0; i < 4; ++i) out << ' ' << int(item.color[i]);
            out << ' ' << item.vertices.size();
            for (auto p : item.vertices) out << ' ' << p.x << ' ' << p.y;
            out << '\n';
        }
    }
}

struct Reader
{
    std::istream& in;
    std::unordered_set<int> ids;
    int version = 1;

    int number(int lo = -maxValue, int hi = maxValue)
    {
        int value;
        require(bool(in >> value) && value >= lo && value <= hi);
        return value;
    }

    void group(Scene& scene, Group& parent, int depth)
    {
        require(depth <= maxDepth);
        const int count = number(0, maxNodes);
        for (int i = 0; i < count; ++i)
        {
            std::string type, name;
            require(bool(in >> type) && (type == "group" || type == "item"));
            const int id = number(1, 1000000000);
            require(ids.size() < maxNodes && ids.insert(id).second, "Invalid or duplicate node ID.");
            require(bool(in >> std::ws) && in.peek() == '"' && bool(in >> std::quoted(name)));
            require(name.size() <= 4096 && name.find('\0') == std::string::npos);
            std::shared_ptr<SceneNode> n;
            if (type == "group") n = std::make_shared<Group>();
            else n = std::make_shared<Item>();
            n->id = id;
            n->name = name;
            scene.next_id = std::max(scene.next_id, id + 1);
            n->visible = number(0,1) != 0;
            n->position = {number(), number(), number()};
            if (version == 1)
            {
                glm::ivec3 legacy{number(), number(), number()};
                n->rotation = edit::from_degrees(glm::vec3(legacy));
            }
            else
            {
                auto& q = n->rotation;
                require(bool(in >> q.w >> q.x >> q.y >> q.z), "Invalid orientation.");
                float length = glm::length(q);
                require(std::isfinite(length) && std::abs(length-1.f)<.001f, "Invalid orientation.");
                if (std::abs(length-1.f)>2e-7f) q /= length;
            }
            if (type == "group") group(scene, static_cast<Group&>(*n), depth + 1);
            else
            {
                auto& item = static_cast<Item&>(*n);
                item.thickness = number(0, maxValue);
                for (int k = 0; k < 4; ++k) item.color[k] = static_cast<unsigned char>(number(0,255));
                item.vertices.resize(number(0, int(kMaxContourPoints)));
                for (auto& p : item.vertices) p = {number(), number()};
            }
            parent.add_child(n);
        }
    }
};

Scene parse(std::istream& in)
{
    in.imbue(std::locale::classic());
    std::string magic;
    require(bool(in >> magic) && magic == "RP3D", "Not an RP3D project.");
    Reader reader{in, {}};
    reader.version = reader.number();
    require(reader.version == 1 || reader.version == 2, "Unsupported RP3D version.");
    Scene result;
    reader.group(result, result.root, 0);
    in >> std::ws;
    require(in.eof() && !in.bad(), "Unexpected data after the scene.");
    return result;
}
}

bool project::load(Scene& scene, const std::filesystem::path& path, std::string& error)
{
    error.clear();
    try
    {
        std::error_code ec;
        auto size = std::filesystem::file_size(path, ec);
        require(!ec, "Cannot read this file.");
        require(size <= maxBytes, "Project exceeds 32 MiB.");
        std::ifstream in(path, std::ios::binary);
        require(in.is_open(), "Cannot open project.");
        Scene next = parse(in);
        scene = std::move(next);
        return true;
    }
    catch (const std::exception& e) { error = e.what(); return false; }
}

bool project::save(const Scene& scene, const std::filesystem::path& path, std::string& error)
{
    error.clear();
    std::filesystem::path temp;
    try
    {
        std::ostringstream data;
        data.imbue(std::locale::classic());
        data << "RP3D 2\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
        write_group(data, scene.root, 0);
        require(data.good() && data.tellp() <= std::streamoff(maxBytes), "Project exceeds 32 MiB.");
        std::string bytes = data.str();
        // Refuse to replace a working project with one this version could not reopen.
        std::istringstream check(bytes);
        parse(check);
        temp = path;
        temp += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::ofstream out(temp, std::ios::binary);
        require(out.is_open(), "Cannot create a temporary file in this folder.");
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
        require(out.good(), "Could not finish writing project.");
        std::error_code ec;
        std::filesystem::rename(temp, path, ec);
        require(!ec, "Could not replace the destination file. Check permissions.");
        return true;
    }
    catch (const std::exception& e)
    {
        std::error_code ec;
        if (!temp.empty()) std::filesystem::remove(temp, ec);
        error = e.what();
        return false;
    }
}
