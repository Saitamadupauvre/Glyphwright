#include <gtest/gtest.h>
#include <string>
#include <type_traits>
#include "gw/GameLoop.hpp"
#include "gw/System.hpp"
#include "gw/World.hpp"
#include "gw/input/InputState.hpp"

namespace {

struct Seen {
    int fixed = 0;
    int update = 0;
    int render = 0;
};

bool jumping(gw::World& world) {
    return world.hasSingleton<gw::InputState>() && world.singleton<gw::InputState>().isActive("Jump");
}

void count_fixed(gw::World& world) {
    if (jumping(world)) ++world.singleton<Seen>().fixed;
}

void count_update(gw::World& world) {
    if (jumping(world)) ++world.singleton<Seen>().update;
}

void count_render(gw::World& world) {
    if (jumping(world)) ++world.singleton<Seen>().render;
}

class InputDelivery : public ::testing::Test {
protected:
    InputDelivery() : _loop(_world, _registry, 0.1f, 1.0f) {
        _registry.registerSystem({"count_fixed", &count_fixed, gw::Phase::FixedUpdate, {}, {}});
        _registry.registerSystem({"count_update", &count_update, gw::Phase::Update, {}, {}});
        _registry.registerSystem({"count_render", &count_render, gw::Phase::Render, {}, {}});
        _loop.play();
    }

    void press() { _world.singleton<gw::InputState>().press("Jump"); }

    Seen& seen() { return _world.singleton<Seen>(); }

    gw::World _world;
    gw::SystemRegistry _registry;
    gw::GameLoop _loop;
};

} // namespace

static_assert(std::is_trivially_copyable_v<gw::InputState>);

TEST(InputState, NothingIsActiveByDefault) {
    gw::InputState state;
    EXPECT_FALSE(state.isActive("Jump"));
    EXPECT_FALSE(state.isActive(""));
}

TEST(InputState, PressingTwiceStoresOneEntryAndCapacityIsBounded) {
    gw::InputState state;
    EXPECT_TRUE(state.press("Jump"));
    EXPECT_TRUE(state.press("Jump"));
    EXPECT_EQ(state.pendingFixed.count, 1u);
    for (size_t i = 1; i < gw::kMaxInputActions; ++i) EXPECT_TRUE(state.press("Action" + std::to_string(i)));
    EXPECT_FALSE(state.press("OneTooMany"));
    EXPECT_TRUE(state.press("Jump"));
}

TEST_F(InputDelivery, APressIsSeenOnceByEachLogicPhaseAndNeverByRender) {
    press();
    _loop.tick(0.1f);
    _loop.tick(0.1f);
    EXPECT_EQ(seen().fixed, 1);
    EXPECT_EQ(seen().update, 1);
    EXPECT_EQ(seen().render, 0);
}

TEST_F(InputDelivery, APressSurvivesFramesWithoutAFixedStep) {
    press();
    _loop.tick(0.03f);
    EXPECT_EQ(seen().fixed, 0);
    EXPECT_EQ(seen().update, 1);
    _loop.tick(0.08f);
    EXPECT_EQ(seen().fixed, 1);
    EXPECT_EQ(seen().update, 1);
}

TEST_F(InputDelivery, SeveralFixedStepsInOneFrameSeeThePressOnce) {
    press();
    _loop.tick(0.55f);
    EXPECT_EQ(seen().fixed, 1);
}

TEST_F(InputDelivery, NothingStaysActiveAfterTheFrame) {
    press();
    _loop.tick(0.1f);
    EXPECT_FALSE(_world.singleton<gw::InputState>().isActive("Jump"));
}

TEST(InputDeliveryWithoutInput, TickingDoesNotCreateTheSingleton) {
    gw::World world;
    gw::SystemRegistry registry;
    gw::GameLoop loop(world, registry, 0.1f, 1.0f);
    loop.play();
    loop.tick(0.2f);
    EXPECT_FALSE(world.hasSingleton<gw::InputState>());
}
