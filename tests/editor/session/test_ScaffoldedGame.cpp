#include <gtest/gtest.h>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include "gw/Reflection.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/cli/project_scaffold.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/Project.hpp"

using namespace gw::editor::session;
namespace cli = gw::editor::cli;
namespace fs = std::filesystem;

namespace {

constexpr const char* kShiftSystem = R"(#include "gw/DrawBuffer.hpp"
#include "gw/IRenderer.hpp"
#include "gw/Reflection.hpp"
#include "gw/Sprite.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/Velocity.hpp"
#include "gw/World.hpp"
#include "components/Speed.hpp"

namespace {

void scaffolded_shift_system(gw::World& world) {
    const Speed speed;
    world.each<gw::Transform>([&](gw::Entity, gw::Transform& transform) { transform.x += speed.value; });
}

}

ENGINE_REFLECT(Speed, value)
ENGINE_SYSTEM(scaffolded_shift_system, gw::Phase::Update)
)";

constexpr const char* kSpeedComponent = R"(#pragma once
#include "gw/reflect_macro.hpp"

struct Speed {
    float value = 2.0f;
};
)";

std::string shell_quoted(const std::string& value) { return "\"" + value + "\""; }

std::string read_text(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

int run_logged(std::string command, const fs::path& log) {
    command += " > " + shell_quoted(log.string()) + " 2>&1";
#if defined(_WIN32)
    command = shell_quoted(command);
#endif
    return std::system(command.c_str());
}

std::string with_engine_at(const std::string& packageDir) {
    return shell_quoted(GW_TEST_CMAKE_COMMAND) + " -E env " + shell_quoted("Glyphwright_DIR=" + packageDir) + " ";
}

std::string without_engine_location() {
    return shell_quoted(GW_TEST_CMAKE_COMMAND) + " -E env --unset=Glyphwright_DIR --unset=Glyphwright_ROOT ";
}

std::string configure_command(const fs::path& projectRoot) {
    std::string command = shell_quoted(GW_TEST_CMAKE_COMMAND) + " -S " + shell_quoted(projectRoot.string()) + " -B " +
                          shell_quoted((projectRoot / "build" / "cmake").string()) + " -G " +
                          shell_quoted(GW_TEST_CMAKE_GENERATOR);
    const std::string platform = GW_TEST_CMAKE_GENERATOR_PLATFORM;
    if (!platform.empty()) command += " -A " + shell_quoted(platform);
    const std::string toolset = GW_TEST_CMAKE_GENERATOR_TOOLSET;
    if (!toolset.empty()) command += " -T " + shell_quoted(toolset);
    if (std::string(GW_TEST_CMAKE_GENERATOR).find("Visual Studio") == std::string::npos) {
        command += " -DCMAKE_BUILD_TYPE=" GW_TEST_BUILD_CONFIG;
        command += " " + shell_quoted("-DCMAKE_CXX_COMPILER=" + std::string(GW_TEST_CXX_COMPILER));
        command += " " + shell_quoted("-DCMAKE_MAKE_PROGRAM=" + std::string(GW_TEST_CMAKE_MAKE_PROGRAM));
    }
    return command;
}

std::string build_command(const fs::path& projectRoot) {
    return shell_quoted(GW_TEST_CMAKE_COMMAND) + " --build " + shell_quoted((projectRoot / "build" / "cmake").string()) +
           " --config " GW_TEST_BUILD_CONFIG;
}

class ScaffoldedGameTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        _dir = fs::temp_directory_path() / ("gw scaffolded game " + std::to_string(stamp));
        fs::create_directories(_dir);
        _log = _dir / "cmake.log";
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(_dir, ec);
    }

    fs::path _dir;
    fs::path _log;
};

}

TEST_F(ScaffoldedGameTest, OutOfTreeProjectBuildsAndPlays) {
    const cli::ScaffoldResult created = cli::create_project("outside", _dir);
    ASSERT_TRUE(created.ok) << created.error;
    const fs::path modulePath = default_game_module_path(created.projectRoot);

    const std::string configure = with_engine_at(GW_TEST_ENGINE_PACKAGE_DIR) + configure_command(created.projectRoot);

    ASSERT_EQ(run_logged(configure, _log), 0) << read_text(_log);
    ASSERT_EQ(run_logged(build_command(created.projectRoot), _log), 0) << read_text(_log);
    ASSERT_TRUE(fs::is_regular_file(modulePath)) << read_text(_log);

    gw::SystemRegistry& systems = gw::SystemRegistry::instance();
    gw::ReflectionRegistry& reflection = gw::ReflectionRegistry::instance();
    const size_t systemCount = systems.size();
    const size_t typeCount = reflection.all().size();

    const ProjectLoadResult loaded = load_project(created.projectRoot);
    ASSERT_TRUE(loaded.ok) << loaded.error;
    gw::World world;
    ASSERT_TRUE(load_scene(world, reflection, loaded.project).ok);
    const gw::Entity entity = world.createEntity();
    world.addComponent<gw::Transform>(entity, gw::Transform{});

    {
        PlayController play(world, systems, reflection, engine_scene_bindings(), loaded.project.gameModulePath);
        ASSERT_TRUE(play.play()) << play.lastError();
        EXPECT_EQ(systems.size(), systemCount);
    }

    fs::create_directories(created.projectRoot / "src" / "components");
    std::ofstream(created.projectRoot / "src" / "components" / "Speed.hpp") << kSpeedComponent;
    std::ofstream(created.projectRoot / "src" / "systems" / "shift_system.cpp") << kShiftSystem;

    ASSERT_EQ(run_logged(configure, _log), 0) << read_text(_log);
    ASSERT_EQ(run_logged(build_command(created.projectRoot), _log), 0) << read_text(_log);

    PlayController play(world, systems, reflection, engine_scene_bindings(), loaded.project.gameModulePath);
    ASSERT_TRUE(play.play()) << play.lastError();
    EXPECT_EQ(systems.size(), systemCount + 1);
    EXPECT_EQ(reflection.all().size(), typeCount + 1);
    play.frame(0.016f);
    EXPECT_FLOAT_EQ(world.getComponent<gw::Transform>(world.allEntities().front())->x, 2.0f);

    play.stop();
    EXPECT_EQ(systems.size(), systemCount);
    EXPECT_EQ(reflection.all().size(), typeCount);
}

TEST_F(ScaffoldedGameTest, ConfigureFailsWithoutAnEngineLocation) {
    const cli::ScaffoldResult created = cli::create_project("lost", _dir);
    ASSERT_TRUE(created.ok) << created.error;

    EXPECT_NE(run_logged(without_engine_location() + configure_command(created.projectRoot), _log), 0);
    EXPECT_NE(read_text(_log).find("Glyphwright"), std::string::npos) << read_text(_log);
}
