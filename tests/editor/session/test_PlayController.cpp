#include <gtest/gtest.h>
#include <filesystem>
#include "gw/DrawBuffer.hpp"
#include "gw/Reflection.hpp"
#include "gw/Sprite.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/Project.hpp"

using namespace gw::editor::session;
namespace fs = std::filesystem;

namespace {

class PlayTest : public ::testing::Test {
protected:
    gw::Entity spawn(float x) {
        gw::Entity e = _world.createEntity();
        _world.addComponent<gw::Transform>(e, gw::Transform{x, 0.0f, 0.0f, 1.0f, 1.0f});
        _world.addComponent<gw::Sprite>(e, gw::Sprite{});
        return e;
    }

    PlayController make(fs::path module) {
        return PlayController(_world, gw::SystemRegistry::instance(), gw::ReflectionRegistry::instance(),
                              engine_scene_bindings(), std::move(module));
    }

    float firstX() {
        gw::Entity e = _world.allEntities().front();
        return _world.getComponent<gw::Transform>(e)->x;
    }

    gw::World _world;
};

}

TEST_F(PlayTest, StartsStoppedAndRendersTheSceneWithoutPlaying) {
    spawn(1.0f);
    PlayController play = make({});
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);

    play.frame(0.016f);
    EXPECT_EQ(_world.singleton<gw::DrawBuffer>().size(), 1u);
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
}

TEST_F(PlayTest, EmptySceneProducesZeroDrawCommands) {
    PlayController play = make({});
    play.frame(0.016f);
    EXPECT_TRUE(_world.singleton<gw::DrawBuffer>().empty());
}

TEST_F(PlayTest, PlayWithoutModuleUsesEngineSystemsOnly) {
    spawn(1.0f);
    PlayController play = make({});
    ASSERT_TRUE(play.play());
    EXPECT_EQ(play.state(), gw::GameLoop::State::Playing);
    play.frame(0.016f);
    EXPECT_EQ(_world.singleton<gw::DrawBuffer>().size(), 1u);
    play.stop();
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
}

TEST_F(PlayTest, MissingModuleFailsPlayAndKeepsSceneAndLoopStopped) {
    spawn(1.0f);
    PlayController play = make(fs::temp_directory_path() / "gw_no_such_module.dll");
    EXPECT_FALSE(play.play());
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
    EXPECT_NE(play.lastError().find("not found"), std::string::npos);
    EXPECT_EQ(_world.aliveCount(), 1u);
}

TEST_F(PlayTest, ModuleWithoutEntryPointFailsAndRollsRegistryBack) {
    spawn(1.0f);
    const size_t systems = gw::SystemRegistry::instance().size();
    PlayController play = make(GW_TEST_RENDERER_NO_SYMBOL_PATH);
    EXPECT_FALSE(play.play());
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
    EXPECT_EQ(gw::SystemRegistry::instance().size(), systems);
}

TEST_F(PlayTest, GameModuleSystemsRunWhilePlaying) {
    spawn(10.0f);
    PlayController play = make(GW_TEST_GAME_MODULE_PATH);
    ASSERT_TRUE(play.play()) << play.lastError();

    play.frame(0.016f);
    play.frame(0.016f);
    EXPECT_FLOAT_EQ(firstX(), 12.0f);
}

TEST_F(PlayTest, StopRestoresTheSerializedSceneAndUnloadsTheModule) {
    spawn(10.0f);
    const size_t systems = gw::SystemRegistry::instance().size();
    const size_t types = gw::ReflectionRegistry::instance().all().size();
    PlayController play = make(GW_TEST_GAME_MODULE_PATH);

    ASSERT_TRUE(play.play()) << play.lastError();
    EXPECT_GT(gw::SystemRegistry::instance().size(), systems);
    play.frame(0.016f);
    ASSERT_FLOAT_EQ(firstX(), 11.0f);

    play.stop();
    EXPECT_EQ(play.state(), gw::GameLoop::State::Stopped);
    EXPECT_EQ(_world.aliveCount(), 1u);
    EXPECT_FLOAT_EQ(firstX(), 10.0f);
    EXPECT_EQ(gw::SystemRegistry::instance().size(), systems);
    EXPECT_EQ(gw::ReflectionRegistry::instance().all().size(), types);
}

TEST_F(PlayTest, RepeatedPlayStopCyclesAlwaysStartFromTheSavedScene) {
    spawn(5.0f);
    const size_t systems = gw::SystemRegistry::instance().size();
    PlayController play = make(GW_TEST_GAME_MODULE_PATH);

    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(play.play()) << play.lastError();
        play.frame(0.016f);
        EXPECT_FLOAT_EQ(firstX(), 6.0f);
        play.stop();
        EXPECT_FLOAT_EQ(firstX(), 5.0f);
        EXPECT_EQ(gw::SystemRegistry::instance().size(), systems);
    }
}

TEST_F(PlayTest, StopWithoutPlayAndDoubleStopAreNoOps) {
    spawn(1.0f);
    PlayController play = make(GW_TEST_GAME_MODULE_PATH);
    play.stop();
    ASSERT_TRUE(play.play());
    play.stop();
    play.stop();
    EXPECT_EQ(_world.aliveCount(), 1u);
    EXPECT_FLOAT_EQ(firstX(), 1.0f);
}

TEST_F(PlayTest, PauseFreezesTheGameAndResumeContinues) {
    spawn(0.0f);
    PlayController play = make(GW_TEST_GAME_MODULE_PATH);
    ASSERT_TRUE(play.play());
    play.frame(0.016f);
    play.pause();
    EXPECT_EQ(play.state(), gw::GameLoop::State::Paused);
    play.frame(0.016f);
    EXPECT_FLOAT_EQ(firstX(), 1.0f);
    EXPECT_EQ(_world.singleton<gw::DrawBuffer>().size(), 1u);

    ASSERT_TRUE(play.play());
    EXPECT_EQ(play.state(), gw::GameLoop::State::Playing);
    play.frame(0.016f);
    EXPECT_FLOAT_EQ(firstX(), 2.0f);
}

TEST_F(PlayTest, EntitiesCreatedWhilePlayingDisappearOnStop) {
    spawn(0.0f);
    PlayController play = make({});
    ASSERT_TRUE(play.play());
    spawn(9.0f);
    ASSERT_EQ(_world.aliveCount(), 2u);
    play.stop();
    EXPECT_EQ(_world.aliveCount(), 1u);
}

TEST_F(PlayTest, DestructorWhilePlayingRestoresAndUnloads) {
    spawn(3.0f);
    const size_t systems = gw::SystemRegistry::instance().size();
    {
        PlayController play = make(GW_TEST_GAME_MODULE_PATH);
        ASSERT_TRUE(play.play());
        play.frame(0.016f);
    }
    EXPECT_FLOAT_EQ(firstX(), 3.0f);
    EXPECT_EQ(gw::SystemRegistry::instance().size(), systems);
}

TEST(SampleProject, OpeningDemoShowsItsEntitiesAsDrawCommands) {
    ProjectLoadResult project = load_project(GW_SAMPLE_DEMO_DIR);
    ASSERT_TRUE(project.ok) << project.error;

    gw::World world;
    ASSERT_TRUE(load_scene(world, gw::ReflectionRegistry::instance(), project.project).ok);
    PlayController play(world, gw::SystemRegistry::instance(), gw::ReflectionRegistry::instance(),
                        engine_scene_bindings(), {});
    play.frame(0.016f);

    const gw::DrawBuffer& buffer = world.singleton<gw::DrawBuffer>();
    ASSERT_EQ(buffer.size(), 4u);
    EXPECT_EQ(buffer[0].kind, gw::DrawCommandKind::FilledRect);
}

TEST_F(PlayTest, StopKeepsEntityHandlesAfterEntitiesWereDestroyed) {
    const gw::Entity removed = spawn(1.0f);
    const gw::Entity kept = spawn(2.0f);
    _world.destroyEntity(removed);
    PlayController play = make({});

    ASSERT_TRUE(play.play());
    play.stop();

    EXPECT_TRUE(_world.isAlive(kept));
    EXPECT_FALSE(_world.isAlive(removed));
    EXPECT_EQ(_world.aliveCount(), 1u);
}
