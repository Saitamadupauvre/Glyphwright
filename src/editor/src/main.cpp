#include <iostream>
#include <typeindex>
#include <variant>
#include "gw/Hierarchy.hpp"
#include "gw/Reflection.hpp"
#include "gw/Transform.hpp"
#include "gw/World.hpp"
#include "gw/editor/app/EditorApp.hpp"
#include "gw/editor/cli/cli.hpp"
#include "gw/editor/cli/project_scaffold.hpp"

namespace {

gw::World buildDemoWorld() {
    gw::World world;

    gw::Entity a = world.createEntity();
    world.addComponent<gw::Transform>(a, gw::Transform{1.0f, 2.0f, 0.0f, 1.0f, 1.0f});

    gw::Entity b = world.createEntity();
    world.addComponent<gw::Transform>(b, gw::Transform{5.0f, 5.0f, 90.0f, 2.0f, 2.0f});
    world.addComponent<gw::Hierarchy>(b, gw::Hierarchy{a});

    gw::Entity c = world.createEntity();
    world.addComponent<gw::Transform>(c, gw::Transform{-3.0f, 0.0f, 180.0f, 1.0f, 1.0f});

    return world;
}

std::vector<gw::editor::KnownType> buildKnownTypes() {
    return {
        {std::type_index(typeid(gw::Transform)), "gw::Transform"},
        {std::type_index(typeid(gw::Hierarchy)), "gw::Hierarchy"},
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
    gw::World world = buildDemoWorld();
    gw::editor::EditorApp app(world, gw::ReflectionRegistry::instance(), buildKnownTypes(),
                               std::filesystem::current_path(), {}, command.rendererLibraryPath);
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
