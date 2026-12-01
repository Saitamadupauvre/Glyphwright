#include <gtest/gtest.h>
#include "gw/DrawBuffer.hpp"
#include "gw/GameLoop.hpp"
#include "gw/HierarchyManager.hpp"
#include "gw/Sprite.hpp"
#include "gw/Transform.hpp"
#include "gw/World.hpp"
#include "gw/render_systems.hpp"
#include "gw/transform_systems.hpp"

namespace {

gw::Entity spawn(gw::World& world, float x, float y, int32_t layer = 0, uint32_t color = 0xFFFFFFFFu) {
    gw::Entity e = world.createEntity();
    world.addComponent<gw::Transform>(e, gw::Transform{x, y, 0.0f, 1.0f, 1.0f});
    gw::Sprite sprite;
    sprite.layer = layer;
    sprite.color = color;
    world.addComponent<gw::Sprite>(e, sprite);
    return e;
}

void runRender(gw::World& world) {
    gw::update_world_transforms_system(world);
    gw::begin_draw_buffer_system(world);
    gw::render_sprites_system(world);
}

} // namespace

TEST(RenderSystems, EmptySceneProducesNoCommands) {
    gw::World world;
    runRender(world);
    EXPECT_TRUE(world.singleton<gw::DrawBuffer>().empty());
}

TEST(RenderSystems, SpriteBecomesFilledRect) {
    gw::World world;
    gw::Entity e = spawn(world, 2.0f, 3.0f, 0, 0x11223344u);
    world.getComponent<gw::Transform>(e)->scale_x = 4.0f;
    world.getComponent<gw::Transform>(e)->scale_y = 5.0f;
    world.getComponent<gw::Sprite>(e)->offset_x = 0.5f;
    world.getComponent<gw::Sprite>(e)->offset_y = -1.0f;

    runRender(world);
    const gw::DrawBuffer& buffer = world.singleton<gw::DrawBuffer>();
    ASSERT_EQ(buffer.size(), 1u);
    const gw::DrawCommand& c = buffer[0];
    EXPECT_EQ(c.kind, gw::DrawCommandKind::FilledRect);
    EXPECT_FLOAT_EQ(c.x, 2.5f);
    EXPECT_FLOAT_EQ(c.y, 2.0f);
    EXPECT_FLOAT_EQ(c.w, 4.0f);
    EXPECT_FLOAT_EQ(c.h, 5.0f);
    EXPECT_EQ(c.r, 0x11);
    EXPECT_EQ(c.g, 0x22);
    EXPECT_EQ(c.b, 0x33);
    EXPECT_EQ(c.a, 0x44);
}

TEST(RenderSystems, EntitiesMissingEitherComponentAreSkipped) {
    gw::World world;
    gw::Entity onlyTransform = world.createEntity();
    world.addComponent<gw::Transform>(onlyTransform, gw::Transform{});
    gw::Entity onlySprite = world.createEntity();
    world.addComponent<gw::Sprite>(onlySprite, gw::Sprite{});

    runRender(world);
    EXPECT_TRUE(world.singleton<gw::DrawBuffer>().empty());
}

TEST(RenderSystems, BufferIsClearedAndReusedAcrossFrames) {
    gw::World world;
    spawn(world, 0, 0);
    spawn(world, 1, 1);

    runRender(world);
    runRender(world);
    runRender(world);
    EXPECT_EQ(world.singleton<gw::DrawBuffer>().size(), 2u);
}

TEST(RenderSystems, DestroyedEntityDisappearsNextFrame) {
    gw::World world;
    gw::Entity a = spawn(world, 0, 0);
    spawn(world, 1, 1);
    runRender(world);
    ASSERT_EQ(world.singleton<gw::DrawBuffer>().size(), 2u);

    world.destroyEntity(a);
    runRender(world);
    EXPECT_EQ(world.singleton<gw::DrawBuffer>().size(), 1u);
}

TEST(RenderSystems, CommandsAreOrderedByLayerWithStableTies) {
    gw::World world;
    spawn(world, 1, 0, 5);
    spawn(world, 2, 0, -1);
    spawn(world, 3, 0, 5);
    spawn(world, 4, 0, 0);

    runRender(world);
    const gw::DrawBuffer& buffer = world.singleton<gw::DrawBuffer>();
    ASSERT_EQ(buffer.size(), 4u);
    EXPECT_FLOAT_EQ(buffer[0].x, 2.0f);
    EXPECT_FLOAT_EQ(buffer[1].x, 4.0f);
    EXPECT_FLOAT_EQ(buffer[2].x, 1.0f);
    EXPECT_FLOAT_EQ(buffer[3].x, 3.0f);
}

TEST(RenderSystems, SiblingOrderDrivesDrawOrderWithinALayer) {
    gw::World world;
    const gw::Entity owner = spawn(world, 0, 0);
    const gw::Entity first = spawn(world, 1, 0);
    const gw::Entity second = spawn(world, 2, 0);
    gw::HierarchyManager hierarchy(world);
    ASSERT_TRUE(hierarchy.setParent(first, owner));
    ASSERT_TRUE(hierarchy.setParent(second, owner, first));

    runRender(world);
    const gw::DrawBuffer& buffer = world.singleton<gw::DrawBuffer>();
    ASSERT_EQ(buffer.size(), 3u);
    EXPECT_FLOAT_EQ(buffer[1].x, 2.0f);
    EXPECT_FLOAT_EQ(buffer[2].x, 1.0f);
}

TEST(RenderSystems, LayerStillWinsOverTreeOrder) {
    gw::World world;
    const gw::Entity owner = spawn(world, 0, 0, 1);
    const gw::Entity child = spawn(world, 5, 0, 0);
    ASSERT_TRUE(gw::HierarchyManager(world).setParent(child, owner));

    runRender(world);
    const gw::DrawBuffer& buffer = world.singleton<gw::DrawBuffer>();
    ASSERT_EQ(buffer.size(), 2u);
    EXPECT_FLOAT_EQ(buffer[0].x, 5.0f);
    EXPECT_FLOAT_EQ(buffer[1].x, 0.0f);
}

TEST(RenderSystems, RegisteredSystemsRunInOrderThroughGameLoop) {
    gw::World world;
    spawn(world, 1, 1);
    gw::GameLoop loop(world);
    loop.renderFrame();
    loop.renderFrame();
    EXPECT_EQ(world.singleton<gw::DrawBuffer>().size(), 1u);
}

TEST(DrawBuffer, TranslateShiftsEveryCommand) {
    gw::DrawBuffer buffer;
    buffer.push(gw::DrawCommand{gw::DrawCommandKind::FilledRect, 1, 2, 1, 1, 0, 0, 0, 0});
    buffer.push(gw::DrawCommand{gw::DrawCommandKind::FilledRect, -1, 0, 1, 1, 0, 0, 0, 0});
    buffer.translate(10.0f, 20.0f);
    EXPECT_FLOAT_EQ(buffer[0].x, 11.0f);
    EXPECT_FLOAT_EQ(buffer[0].y, 22.0f);
    EXPECT_FLOAT_EQ(buffer[1].x, 9.0f);
}

TEST(DrawBuffer, SortOnEmptyAndSingleIsSafe) {
    gw::DrawBuffer buffer;
    buffer.sortByLayer();
    EXPECT_TRUE(buffer.empty());
    buffer.push(gw::DrawCommand{}, 3);
    buffer.sortByLayer();
    EXPECT_EQ(buffer.size(), 1u);
}
