#pragma once
#include "Scene.h"
#include <filesystem>

namespace project
{
    bool save(const Scene& scene, const std::filesystem::path& path, std::string& error);
    bool load(Scene& scene, const std::filesystem::path& path, std::string& error);
}
