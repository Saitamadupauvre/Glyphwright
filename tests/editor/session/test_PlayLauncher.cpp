#include <gtest/gtest.h>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>
#include <thread>
#include "gw/Reflection.hpp"
#include "gw/System.hpp"
#include "gw/editor/session/PlayLauncher.hpp"
#include "gw/editor/session/Project.hpp"

using namespace gw::editor::session;

namespace {

BuildResult succeeded() {
    BuildResult result;
    result.ok = true;
    return result;
}

class Gate {
public:
    ~Gate() { open(); }

    void open() {
        if (_open) return;
        _open = true;
        _promise.set_value();
    }

    PlayLauncher::BuildFn build(int& calls) {
        return [future = _future, &calls] {
            ++calls;
            future.wait();
            return succeeded();
        };
    }

private:
    std::promise<void> _promise;
    std::shared_future<void> _future = _promise.get_future().share();
    bool _open = false;
};

LaunchStatus finish(PlayLauncher& launcher) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    LaunchStatus status = launcher.poll();
    while (launcher.busy() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        status = launcher.poll();
    }
    return status;
}

class PlayLauncherTest : public ::testing::Test {
protected:
    gw::World _world;
    PlayController _play{_world, gw::SystemRegistry::instance(), gw::ReflectionRegistry::instance(),
                         engine_scene_bindings(), {}};
};

}

TEST_F(PlayLauncherTest, WithoutBuildStepPlaysImmediately) {
    PlayLauncher launcher(_play, {});
    EXPECT_EQ(launcher.requestPlay(), LaunchStatus::Playing);
    EXPECT_FALSE(launcher.busy());
    EXPECT_TRUE(_play.isPlaying());
}

TEST_F(PlayLauncherTest, PollAndCancelWithoutARequestDoNothing) {
    PlayLauncher launcher(_play, {});
    EXPECT_EQ(launcher.poll(), LaunchStatus::Idle);
    EXPECT_FALSE(launcher.cancel());
    EXPECT_EQ(_play.state(), gw::GameLoop::State::Stopped);
}

TEST_F(PlayLauncherTest, PlaysOnlyAfterTheBuildFinishes) {
    int calls = 0;
    std::unique_ptr<PlayLauncher> launcher;
    Gate gate;
    launcher = std::make_unique<PlayLauncher>(_play, gate.build(calls));

    EXPECT_EQ(launcher->requestPlay(), LaunchStatus::Building);
    EXPECT_EQ(launcher->poll(), LaunchStatus::Building);
    EXPECT_EQ(_play.state(), gw::GameLoop::State::Stopped);

    gate.open();
    EXPECT_EQ(finish(*launcher), LaunchStatus::Playing);
    EXPECT_TRUE(_play.isPlaying());
    EXPECT_EQ(launcher->poll(), LaunchStatus::Idle);
}

TEST_F(PlayLauncherTest, RepeatedRequestsStartASingleBuild) {
    int calls = 0;
    std::unique_ptr<PlayLauncher> launcher;
    Gate gate;
    launcher = std::make_unique<PlayLauncher>(_play, gate.build(calls));

    launcher->requestPlay();
    EXPECT_EQ(launcher->requestPlay(), LaunchStatus::Building);
    gate.open();
    finish(*launcher);
    EXPECT_EQ(calls, 1);
}

TEST_F(PlayLauncherTest, CancelledBuildDoesNotStartPlaying) {
    int calls = 0;
    std::unique_ptr<PlayLauncher> launcher;
    Gate gate;
    launcher = std::make_unique<PlayLauncher>(_play, gate.build(calls));

    launcher->requestPlay();
    EXPECT_TRUE(launcher->cancel());
    EXPECT_FALSE(launcher->cancel());
    EXPECT_FALSE(launcher->building());
    EXPECT_TRUE(launcher->busy());
    EXPECT_EQ(launcher->poll(), LaunchStatus::Idle);

    gate.open();
    EXPECT_EQ(finish(*launcher), LaunchStatus::Idle);
    EXPECT_EQ(_play.state(), gw::GameLoop::State::Stopped);
}

TEST_F(PlayLauncherTest, RequestingAgainAfterCancelReusesTheRunningBuild) {
    int calls = 0;
    std::unique_ptr<PlayLauncher> launcher;
    Gate gate;
    launcher = std::make_unique<PlayLauncher>(_play, gate.build(calls));

    launcher->requestPlay();
    launcher->cancel();
    EXPECT_EQ(launcher->requestPlay(), LaunchStatus::Building);
    gate.open();
    EXPECT_EQ(finish(*launcher), LaunchStatus::Playing);
    EXPECT_EQ(calls, 1);
}

TEST_F(PlayLauncherTest, FailedBuildStaysStoppedAndCanBeRetried) {
    int calls = 0;
    PlayLauncher launcher(_play, [&calls] {
        if (++calls > 1) return succeeded();
        BuildResult result;
        result.error = "game build failed";
        return result;
    });

    launcher.requestPlay();
    EXPECT_EQ(finish(launcher), LaunchStatus::Failed);
    EXPECT_EQ(launcher.lastError(), "game build failed");
    EXPECT_EQ(_play.state(), gw::GameLoop::State::Stopped);

    launcher.requestPlay();
    EXPECT_EQ(finish(launcher), LaunchStatus::Playing);
    EXPECT_TRUE(launcher.lastError().empty());
}

TEST_F(PlayLauncherTest, ThrowingBuildIsReportedAsAFailure) {
    PlayLauncher launcher(_play, []() -> BuildResult { throw std::runtime_error("boom"); });
    launcher.requestPlay();
    EXPECT_EQ(finish(launcher), LaunchStatus::Failed);
    EXPECT_NE(launcher.lastError().find("boom"), std::string::npos);
    EXPECT_EQ(_play.state(), gw::GameLoop::State::Stopped);
}

TEST_F(PlayLauncherTest, ResumingFromPauseDoesNotRebuild) {
    int calls = 0;
    PlayLauncher launcher(_play, [&calls] {
        ++calls;
        return succeeded();
    });
    launcher.requestPlay();
    ASSERT_EQ(finish(launcher), LaunchStatus::Playing);

    _play.pause();
    EXPECT_EQ(launcher.requestPlay(), LaunchStatus::Playing);
    EXPECT_TRUE(_play.isPlaying());
    EXPECT_EQ(launcher.requestPlay(), LaunchStatus::Playing);
    EXPECT_EQ(calls, 1);
}

TEST_F(PlayLauncherTest, MissingModuleAfterASuccessfulBuildFails) {
    PlayController play(_world, gw::SystemRegistry::instance(), gw::ReflectionRegistry::instance(),
                        engine_scene_bindings(), "gw_no_such_module.dll");
    PlayLauncher launcher(play, succeeded);
    launcher.requestPlay();
    EXPECT_EQ(finish(launcher), LaunchStatus::Failed);
    EXPECT_NE(launcher.lastError().find("not found"), std::string::npos);
}
