#include <gtest/gtest.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include "gw/Reflection.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/cli/project_scaffold.hpp"
#include "gw/editor/session/GameBuilder.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/PlayLauncher.hpp"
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

std::string read_text(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

class GameBuilderTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        _dir = fs::temp_directory_path() / ("gw game builder " + std::to_string(stamp));
        fs::create_directories(_dir);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(_dir, ec);
    }

    fs::path scaffold(const std::string& name) {
        const cli::ScaffoldResult created = cli::create_project(name, _dir);
        EXPECT_TRUE(created.ok) << created.error;
        return created.projectRoot;
    }

    fs::path _dir;
};

}

TEST(SummarizeBuildLog, EmptyLogOrZeroLinesGivesNothing) {
    EXPECT_EQ(summarize_build_log("", 5), "");
    EXPECT_EQ(summarize_build_log("\r\n\n", 5), "");
    EXPECT_EQ(summarize_build_log("a error\n", 0), "");
}

TEST(SummarizeBuildLog, KeepsTheFirstErrorLinesInOrder) {
    const std::string log = "start\r\nfile.cpp(1): error C1\r\nnote\nCMake Error at x\nfile.cpp(3): ERROR C3\n";
    EXPECT_EQ(summarize_build_log(log, 2), "file.cpp(1): error C1\nCMake Error at x");
}

TEST(SummarizeBuildLog, FallsBackToTheLastLinesWithoutAnyError) {
    EXPECT_EQ(summarize_build_log("one\ntwo\nthree", 2), "two\nthree");
    EXPECT_EQ(summarize_build_log("one", 2), "one");
}

TEST(DefaultBuildSettings, PointsAtTheExportedEnginePackage) {
    const BuildSettings settings = default_build_settings();
    EXPECT_TRUE(fs::is_regular_file(fs::path(settings.enginePackageDir) / "GlyphwrightConfig.cmake"));
    EXPECT_TRUE(fs::is_regular_file(fs::path(settings.enginePackageDir) / "GlyphwrightTargets.cmake"));
    EXPECT_FALSE(settings.cmakeCommand.empty());
    EXPECT_FALSE(settings.generator.empty());
    EXPECT_FALSE(settings.config.empty());
}

TEST_F(GameBuilderTest, ProjectWithoutCmakeFileHasNothingToBuild) {
    const BuildResult result = build_game(_dir, default_build_settings());
    EXPECT_TRUE(result.ok) << result.error;
    EXPECT_FALSE(fs::exists(_dir / "build"));
}

TEST_F(GameBuilderTest, MissingCmakeExecutableFails) {
    BuildSettings settings = default_build_settings();
    settings.cmakeCommand = (_dir / "no cmake here").string();
    const BuildResult result = build_game(scaffold("nocmake"), settings);
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.error.find("configure failed"), std::string::npos) << result.error;
}

TEST_F(GameBuilderTest, WrongEngineLocationFailsAndReportsIt) {
    BuildSettings settings = default_build_settings();
    settings.enginePackageDir = (_dir / "no engine here").generic_string();
    const BuildResult result = build_game(scaffold("lost"), settings);
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.error.find("configure failed"), std::string::npos) << result.error;
    EXPECT_NE(read_text(result.logPath).find("Glyphwright"), std::string::npos);
}

TEST_F(GameBuilderTest, PlayBuildsAnOutOfTreeProjectAndPicksUpSourceChanges) {
    const fs::path root = scaffold("outside");
    const BuildSettings settings = default_build_settings();
    const ProjectLoadResult loaded = load_project(root);
    ASSERT_TRUE(loaded.ok) << loaded.error;

    gw::SystemRegistry& systems = gw::SystemRegistry::instance();
    gw::ReflectionRegistry& reflection = gw::ReflectionRegistry::instance();
    const size_t systemCount = systems.size();
    const size_t typeCount = reflection.all().size();

    gw::World world;
    ASSERT_TRUE(load_scene(world, reflection, loaded.project).ok);
    world.addComponent<gw::Transform>(world.createEntity(), gw::Transform{});

    PlayController play(world, systems, reflection, engine_scene_bindings(), loaded.project.gameModulePath);
    PlayLauncher launcher(play, [root, settings] { return build_game(root, settings); });
    const auto run = [&launcher] {
        LaunchStatus status = launcher.requestPlay();
        while (status == LaunchStatus::Building) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            status = launcher.poll();
        }
        return status;
    };
    const auto x = [&world] { return world.getComponent<gw::Transform>(world.allEntities().front())->x; };

    ASSERT_EQ(run(), LaunchStatus::Playing) << launcher.lastError();
    EXPECT_TRUE(fs::is_regular_file(loaded.project.gameModulePath));
    EXPECT_EQ(systems.size(), systemCount);
    play.stop();

    fs::create_directories(root / "src" / "components");
    std::ofstream(root / "src" / "components" / "Speed.hpp") << kSpeedComponent;
    std::ofstream(root / "src" / "systems" / "shift_system.cpp") << kShiftSystem;

    ASSERT_EQ(run(), LaunchStatus::Playing) << launcher.lastError();
    EXPECT_EQ(systems.size(), systemCount + 1);
    EXPECT_EQ(reflection.all().size(), typeCount + 1);
    play.frame(0.016f);
    EXPECT_FLOAT_EQ(x(), 2.0f);
    play.stop();

    std::ofstream(root / "src" / "systems" / "broken.cpp") << "this does not compile\n";

    EXPECT_EQ(run(), LaunchStatus::Failed);
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
    EXPECT_NE(launcher.lastError().find("build failed"), std::string::npos) << launcher.lastError();
    EXPECT_NE(launcher.lastError().find("broken.cpp"), std::string::npos) << launcher.lastError();
    EXPECT_EQ(launcher.lastError().find(_dir.filename().string()), std::string::npos) << launcher.lastError();
    EXPECT_EQ(systems.size(), systemCount);
    EXPECT_EQ(reflection.all().size(), typeCount);
    EXPECT_FLOAT_EQ(x(), 0.0f);
}

TEST_F(GameBuilderTest, SampleDemoBuildsOutsideTheEngineTree) {
    const fs::path root = _dir / "demo";
    fs::create_directories(root);
    fs::copy(fs::path(GW_SAMPLE_DEMO_DIR) / "src", root / "src",
             fs::copy_options::recursive);
    fs::copy_file(fs::path(GW_SAMPLE_DEMO_DIR) / "CMakeLists.txt", root / "CMakeLists.txt");

    const BuildResult result = build_game(root, default_build_settings());
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_TRUE(fs::is_regular_file(default_game_module_path(root)));
}
