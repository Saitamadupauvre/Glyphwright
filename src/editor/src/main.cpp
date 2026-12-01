#include <iostream>
#include <typeindex>
#include <variant>
#include "gw/Collider2D.hpp"
#include "gw/Hierarchy.hpp"
#include "gw/Reflection.hpp"
#include "gw/Sprite.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/Velocity.hpp"
#include "gw/World.hpp"
#include "gw/editor/app/EditorApp.hpp"
#include "gw/editor/cli/cli.hpp"
#include "gw/editor/cli/project_scaffold.hpp"
#include "gw/editor/session/GameBuilder.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/Project.hpp"
#include "gw/editor/session/default_renderer.hpp"

namespace {

std::vector<gw::editor::KnownType> buildKnownTypes() {
    return {
        {std::type_index(typeid(gw::Transform)), "gw::Transform"},
        {std::type_index(typeid(gw::Hierarchy)), "gw::Hierarchy"},
        {std::type_index(typeid(gw::Sprite)), "gw::Sprite"},
        {std::type_index(typeid(gw::Velocity)), "gw::Velocity"},
        {std::type_index(typeid(gw::Collider2D)), "gw::Collider2D"},
    };
}

int runNew(const gw::editor::cli::NewCommand& command) {
    gw::editor::cli::ScaffoldResult result = gw::editor::cli::create_project(command.name, command.parentPath);
    if (!result.ok) {
        std::cerr << "Error: " << result.error << "\n";
        return 1;
    }
    std::cout << "Created project '" << command.name << "' at " << result.projectRoot.string() << "\n";
    return 0;
}

int runOpen(const gw::editor::cli::OpenCommand& command) {
    gw::editor::session::ProjectLoadResult loaded = gw::editor::session::load_project(command.projectPath);
    if (!loaded.ok) {
        std::cerr << "Error: " << loaded.error << "\n";
        return 1;
    }

    gw::World world;
    gw::ReflectionRegistry& reflection = gw::ReflectionRegistry::instance();
    gw::editor::session::SceneLoadResult scene = gw::editor::session::load_scene(world, reflection, loaded.project);
    if (!scene.ok) {
        std::cerr << "Error: " << scene.error << "\n";
        return 1;
    }

    gw::editor::session::PlayController play(world, gw::SystemRegistry::instance(), reflection,
                                             gw::editor::session::engine_scene_bindings(),
                                             loaded.project.gameModulePath);
    gw::editor::EditorApp app(world, reflection, play, buildKnownTypes(), loaded.project.root, {},
                              gw::editor::session::resolve_renderer_path(
                                  command.rendererLibraryPath, gw::editor::session::executable_directory()),
                              [root = loaded.project.root, settings = gw::editor::session::default_build_settings()] {
                                  return gw::editor::session::build_game(root, settings);
                              },
                              loaded.project.scenePath);
    app.run();
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    gw::editor::cli::Command command = gw::editor::cli::parse_command_line(argc, argv);

    if (auto* exit = std::get_if<gw::editor::cli::ExitCommand>(&command)) {
        std::cout << exit->out;
        std::cerr << exit->err;
        return exit->code;
    }
    if (auto* created = std::get_if<gw::editor::cli::NewCommand>(&command)) return runNew(*created);
    return runOpen(std::get<gw::editor::cli::OpenCommand>(command));
}
