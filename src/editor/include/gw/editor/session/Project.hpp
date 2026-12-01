#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "gw/Reflection.hpp"
#include "gw/World.hpp"
#include "gw/editor/commands/ComponentType.hpp"
#include "gw/scene/SceneTypes.hpp"

namespace gw::editor::session {

struct Project {
    std::string name;
    std::filesystem::path root;
    std::filesystem::path scenePath;
    std::filesystem::path gameModulePath;
};

struct ProjectLoadResult {
    bool ok = false;
    Project project;
    std::string error;
};

struct SceneLoadResult {
    bool ok = false;
    std::string error;
};

std::filesystem::path default_game_module_path(const std::filesystem::path& root);

ProjectLoadResult load_project(const std::filesystem::path& start);

const std::vector<SceneComponentBinding>& engine_scene_bindings();

const std::vector<ComponentType>& engine_component_types();

SceneLoadResult load_scene(World& world, const ReflectionRegistry& registry, const Project& project);

std::string save_scene(const World& world, const ReflectionRegistry& registry,
                       const std::filesystem::path& scenePath);

} // namespace gw::editor::session
