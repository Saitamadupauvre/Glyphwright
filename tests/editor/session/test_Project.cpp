#include <gtest/gtest.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include "gw/Sprite.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/cli/project_scaffold.hpp"
#include "gw/editor/session/Project.hpp"

using namespace gw::editor::session;
namespace fs = std::filesystem;

namespace {

class ProjectTest : public ::testing::Test {
protected:
    void SetUp() override {
        static std::atomic<int> counter{0};
        _dir = fs::temp_directory_path() / ("gw_project_" + std::to_string(counter++) + "_" +
                                            std::to_string(reinterpret_cast<uintptr_t>(this)));
        fs::remove_all(_dir);
        fs::create_directories(_dir);
    }
    void TearDown() override { fs::remove_all(_dir); }

    void write(const fs::path& path, const std::string& text) {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

    fs::path _dir;
};

const char* kSceneWithOneSprite =
    R"({"entities":[{"id":1,"generation":0,"components":[)"
    R"({"type":"gw::Transform","fields":{"x":3,"y":4,"rotation":0,"scale_x":2,"scale_y":1}},)"
    R"({"type":"gw::Sprite","fields":{"texture_id":0,"offset_x":0,"offset_y":0,"layer":0,"color":4294967295}})"
    R"(]}],"singletons":{}})";

} // namespace

TEST_F(ProjectTest, LoadsScaffoldedProjectFromItsRoot) {
    auto created = gw::editor::cli::create_project("demo", _dir);
    ASSERT_TRUE(created.ok);

    ProjectLoadResult result = load_project(created.projectRoot);
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(result.project.name, "demo");
    EXPECT_EQ(result.project.scenePath, created.projectRoot / "scenes/main.scene.json");
    EXPECT_EQ(result.project.gameModulePath, default_game_module_path(created.projectRoot));
}

TEST_F(ProjectTest, LoadsFromASubdirectory) {
    auto created = gw::editor::cli::create_project("demo", _dir);
    ASSERT_TRUE(created.ok);
    ProjectLoadResult result = load_project(created.projectRoot / "src" / "systems");
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(fs::weakly_canonical(result.project.root), fs::weakly_canonical(created.projectRoot));
}

TEST_F(ProjectTest, NoManifestIsAnError) {
    ProjectLoadResult result = load_project(_dir);
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.error.find("project.json"), std::string::npos);
}

TEST_F(ProjectTest, MalformedManifestIsAnError) {
    write(_dir / "project.json", "{ not json");
    EXPECT_FALSE(load_project(_dir).ok);
    write(_dir / "project.json", "[1,2]");
    EXPECT_FALSE(load_project(_dir).ok);
}

TEST_F(ProjectTest, ManifestWithoutDefaultSceneIsAnError) {
    write(_dir / "project.json", R"({"name":"x"})");
    ProjectLoadResult result = load_project(_dir);
    EXPECT_FALSE(result.ok);
    EXPECT_NE(result.error.find("defaultScene"), std::string::npos);
}

TEST_F(ProjectTest, NameDefaultsToFolderAndGameModuleCanBeOverridden) {
    write(_dir / "project.json", R"({"defaultScene":"a.json","gameModule":"out/mod.dll"})");
    ProjectLoadResult result = load_project(_dir);
    ASSERT_TRUE(result.ok) << result.error;
    EXPECT_EQ(result.project.name, _dir.filename().string());
    EXPECT_EQ(result.project.gameModulePath, _dir / "out/mod.dll");
}

TEST_F(ProjectTest, LoadsSceneEntitiesIntoWorld) {
    write(_dir / "project.json", R"({"defaultScene":"s.json"})");
    write(_dir / "s.json", kSceneWithOneSprite);
    ProjectLoadResult project = load_project(_dir);
    ASSERT_TRUE(project.ok);

    gw::World world;
    SceneLoadResult scene = load_scene(world, gw::ReflectionRegistry::instance(), project.project);
    ASSERT_TRUE(scene.ok) << scene.error;
    ASSERT_EQ(world.aliveCount(), 1u);
    gw::Entity e = world.allEntities().front();
    ASSERT_NE(world.getComponent<gw::Transform>(e), nullptr);
    EXPECT_FLOAT_EQ(world.getComponent<gw::Transform>(e)->x, 3.0f);
    ASSERT_NE(world.getComponent<gw::Sprite>(e), nullptr);
    EXPECT_EQ(world.getComponent<gw::Sprite>(e)->color, 0xFFFFFFFFu);
}

TEST_F(ProjectTest, EmptySceneLoadsZeroEntities) {
    write(_dir / "project.json", R"({"defaultScene":"s.json"})");
    write(_dir / "s.json", R"({"entities":[],"singletons":{}})");
    ProjectLoadResult project = load_project(_dir);
    ASSERT_TRUE(project.ok);

    gw::World world;
    world.createEntity();
    SceneLoadResult scene = load_scene(world, gw::ReflectionRegistry::instance(), project.project);
    EXPECT_TRUE(scene.ok);
    EXPECT_EQ(world.aliveCount(), 0u);
}

TEST_F(ProjectTest, MissingSceneFileIsAnError) {
    write(_dir / "project.json", R"({"defaultScene":"missing.json"})");
    ProjectLoadResult project = load_project(_dir);
    ASSERT_TRUE(project.ok);

    gw::World world;
    SceneLoadResult scene = load_scene(world, gw::ReflectionRegistry::instance(), project.project);
    EXPECT_FALSE(scene.ok);
    EXPECT_NE(scene.error.find("missing.json"), std::string::npos);
}

TEST_F(ProjectTest, InvalidSceneIsAnErrorAndLeavesWorldEmpty) {
    write(_dir / "project.json", R"({"defaultScene":"s.json"})");
    write(_dir / "s.json", "{ broken");
    ProjectLoadResult project = load_project(_dir);
    ASSERT_TRUE(project.ok);

    gw::World world;
    SceneLoadResult scene = load_scene(world, gw::ReflectionRegistry::instance(), project.project);
    EXPECT_FALSE(scene.ok);
    EXPECT_EQ(world.aliveCount(), 0u);
}

TEST(EngineBindings, CoverNativeAndStdlibComponents) {
    EXPECT_EQ(engine_scene_bindings().size(), 5u);
}

TEST_F(ProjectTest, ASavedSceneLoadsBackWithTheSameValues) {
    Project project;
    project.scenePath = _dir / "main.scene.json";
    write(project.scenePath, kSceneWithOneSprite);
    gw::World world;
    ASSERT_TRUE(load_scene(world, gw::ReflectionRegistry::instance(), project).ok);
    world.getComponent<gw::Transform>(world.allEntities().front())->x = 42.0f;

    ASSERT_EQ(save_scene(world, gw::ReflectionRegistry::instance(), project.scenePath), "");

    gw::World reloaded;
    ASSERT_TRUE(load_scene(reloaded, gw::ReflectionRegistry::instance(), project).ok);
    ASSERT_EQ(reloaded.aliveCount(), 1u);
    EXPECT_FLOAT_EQ(reloaded.getComponent<gw::Transform>(reloaded.allEntities().front())->x, 42.0f);
    EXPECT_FALSE(fs::exists(_dir / "main.scene.json.tmp"));
}

TEST_F(ProjectTest, SavingIntoAMissingDirectoryReportsAnError) {
    gw::World world;
    const std::string error =
        save_scene(world, gw::ReflectionRegistry::instance(), _dir / "missing" / "main.scene.json");
    EXPECT_NE(error.find("cannot write scene"), std::string::npos) << error;
}

TEST_F(ProjectTest, AFailedSaveKeepsTheTargetAndRemovesTheTemporaryFile) {
    const fs::path target = _dir / "main.scene.json";
    write(target / "occupied.txt", "x");
    gw::World world;
    EXPECT_NE(save_scene(world, gw::ReflectionRegistry::instance(), target), "");
    EXPECT_TRUE(fs::exists(target / "occupied.txt"));
    EXPECT_FALSE(fs::exists(_dir / "main.scene.json.tmp"));
}

TEST(EngineComponentTypes, MatchTheSceneBindings) {
    const auto& bindings = engine_scene_bindings();
    const auto& types = engine_component_types();
    ASSERT_EQ(types.size(), bindings.size());
    for (size_t i = 0; i < types.size(); ++i) {
        EXPECT_EQ(types[i].name, bindings[i].name);
        EXPECT_EQ(types[i].type, bindings[i].type);
        EXPECT_EQ(types[i].defaults.size(), types[i].size);
    }
}
