#include <gtest/gtest.h>
#include <filesystem>
#include "gw/Reflection.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/Project.hpp"
#include "gw/editor/state/editor_bindings.hpp"
#include "gw/input/InputState.hpp"

using namespace gw::editor;
using namespace gw::editor::session;

namespace {

class DemoGame : public ::testing::Test {
protected:
    void SetUp() override {
        project = load_project(GW_SAMPLE_DEMO_DIR);
        ASSERT_TRUE(project.ok) << project.error;
        const SceneLoadResult scene = load_scene(world, gw::ReflectionRegistry::instance(), project.project);
        ASSERT_TRUE(scene.ok) << scene.error;
        bindings = load_game_bindings(project.project.root);
        ASSERT_TRUE(bindings.errors.empty());
    }

    gw::Transform playerTransform() { return *world.getComponent<gw::Transform>(world.allEntities().back()); }

    void pressKey(PlayController& play, const char* key) {
        const std::string* action = bindings.map.actionFor("Game", *gw::parse_key_chord(key));
        ASSERT_NE(action, nullptr) << key;
        world.singleton<gw::InputState>().press(*action);
        play.frame(0.02f);
    }

    gw::World world;
    ProjectLoadResult project;
    BindingsLoadResult bindings;
};

} // namespace

TEST_F(DemoGame, ZqsdMoveThePlayerSquareOneStepPerPress) {
    const size_t sceneEntities = world.aliveCount();
    PlayController play(world, gw::SystemRegistry::instance(), gw::ReflectionRegistry::instance(),
                        engine_scene_bindings(), GW_DEMO_MODULE_PATH);
    ASSERT_TRUE(play.play()) << play.lastError();
    ASSERT_EQ(world.aliveCount(), sceneEntities + 1);

    const gw::Transform start = playerTransform();
    pressKey(play, "d");
    EXPECT_FLOAT_EQ(playerTransform().x, start.x + 1.0f);
    pressKey(play, "s");
    EXPECT_FLOAT_EQ(playerTransform().y, start.y + 1.0f);
    pressKey(play, "q");
    EXPECT_FLOAT_EQ(playerTransform().x, start.x);
    pressKey(play, "z");
    EXPECT_FLOAT_EQ(playerTransform().y, start.y);

    play.frame(0.1f);
    EXPECT_FLOAT_EQ(playerTransform().x, start.x);
    EXPECT_FLOAT_EQ(playerTransform().y, start.y);

    play.stop();
    EXPECT_EQ(world.aliveCount(), sceneEntities);
}
