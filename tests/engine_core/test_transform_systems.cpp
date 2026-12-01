#include <gtest/gtest.h>
#include "gw/GameLoop.hpp"
#include "gw/HierarchyManager.hpp"
#include "gw/transform_systems.hpp"
#include "gw/World.hpp"

namespace {

constexpr float kTolerance = 1e-4f;

gw::Entity spawn(gw::World& world, gw::Transform local, gw::Entity parent = gw::kInvalidEntity) {
    const gw::Entity e = world.createEntity();
    world.addComponent<gw::Transform>(e, local);
    if (parent != gw::kInvalidEntity) {
        EXPECT_TRUE(gw::HierarchyManager(world).setParent(e, parent));
    }
    return e;
}

void expectWorld(gw::World& world, gw::Entity e, gw::WorldTransform expected) {
    const gw::WorldTransform* actual = world.getComponent<gw::WorldTransform>(e);
    ASSERT_NE(actual, nullptr);
    EXPECT_NEAR(actual->x, expected.x, kTolerance);
    EXPECT_NEAR(actual->y, expected.y, kTolerance);
    EXPECT_NEAR(actual->rotation, expected.rotation, kTolerance);
    EXPECT_NEAR(actual->scale_x, expected.scale_x, kTolerance);
    EXPECT_NEAR(actual->scale_y, expected.scale_y, kTolerance);
}

} // namespace

TEST(TransformSystems, AnEmptyWorldIsSafe) {
    gw::World world;
    gw::update_world_transforms_system(world);
    EXPECT_TRUE(world.allEntities().empty());
}

TEST(TransformSystems, ARootCopiesItsLocalTransform) {
    gw::World world;
    const gw::Entity e = spawn(world, {1.0f, 2.0f, 30.0f, 3.0f, 4.0f});
    gw::update_world_transforms_system(world);
    expectWorld(world, e, {1.0f, 2.0f, 30.0f, 3.0f, 4.0f});
}

TEST(TransformSystems, NestedParentsCombineRotationAndScale) {
    gw::World world;
    const gw::Entity root = spawn(world, {10.0f, 20.0f, 90.0f, 2.0f, 3.0f});
    const gw::Entity middle = spawn(world, {1.0f, 0.0f, 90.0f, 2.0f, 2.0f}, root);
    const gw::Entity leaf = spawn(world, {1.0f, 1.0f, -45.0f, 0.5f, 1.0f}, middle);
    gw::update_world_transforms_system(world);

    expectWorld(world, middle, {10.0f, 22.0f, 180.0f, 4.0f, 6.0f});
    expectWorld(world, leaf, {6.0f, 16.0f, 135.0f, 2.0f, 6.0f});
}

TEST(TransformSystems, AMirroredParentReversesTheChildRotation) {
    gw::World world;
    const gw::Entity root = spawn(world, {0.0f, 0.0f, 0.0f, -1.0f, 1.0f});
    const gw::Entity child = spawn(world, {2.0f, 0.0f, 30.0f, 1.0f, 1.0f}, root);
    gw::update_world_transforms_system(world);
    expectWorld(world, child, {-2.0f, 0.0f, -30.0f, -1.0f, 1.0f});
}

TEST(TransformSystems, AParentWithAHigherIdIsStillAppliedFirst) {
    gw::World world;
    const gw::Entity child = spawn(world, {1.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    const gw::Entity owner = spawn(world, {5.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    ASSERT_TRUE(gw::HierarchyManager(world).setParent(child, owner));
    gw::update_world_transforms_system(world);
    expectWorld(world, child, {6.0f, 0.0f, 0.0f, 1.0f, 1.0f});
}

TEST(TransformSystems, AnAncestorWithoutATransformPassesTheGrandparentThrough) {
    gw::World world;
    const gw::Entity root = spawn(world, {5.0f, 5.0f, 0.0f, 1.0f, 1.0f});
    const gw::Entity folder = world.createEntity();
    ASSERT_TRUE(gw::HierarchyManager(world).setParent(folder, root));
    const gw::Entity leaf = spawn(world, {1.0f, 1.0f, 0.0f, 1.0f, 1.0f}, folder);
    gw::update_world_transforms_system(world);

    EXPECT_EQ(world.getComponent<gw::WorldTransform>(folder), nullptr);
    expectWorld(world, leaf, {6.0f, 6.0f, 0.0f, 1.0f, 1.0f});
}

TEST(TransformSystems, ChangesAndDetachingAreReflectedOnTheNextRun) {
    gw::World world;
    const gw::Entity root = spawn(world, {5.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    const gw::Entity child = spawn(world, {1.0f, 0.0f, 0.0f, 1.0f, 1.0f}, root);
    gw::update_world_transforms_system(world);

    world.getComponent<gw::Transform>(root)->x = 7.0f;
    gw::update_world_transforms_system(world);
    expectWorld(world, child, {8.0f, 0.0f, 0.0f, 1.0f, 1.0f});

    gw::HierarchyManager(world).detach(child);
    gw::update_world_transforms_system(world);
    expectWorld(world, child, {1.0f, 0.0f, 0.0f, 1.0f, 1.0f});
}

TEST(TransformSystems, RemovingTheTransformDropsTheCache) {
    gw::World world;
    const gw::Entity e = spawn(world, {});
    gw::update_world_transforms_system(world);
    world.removeComponent<gw::Transform>(e);
    gw::update_world_transforms_system(world);
    EXPECT_EQ(world.getComponent<gw::WorldTransform>(e), nullptr);
}

TEST(TransformSystems, TheRegisteredSystemRunsInTheRenderPhase) {
    gw::World world;
    const gw::Entity e = spawn(world, {3.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    gw::GameLoop loop(world);
    loop.renderFrame();
    expectWorld(world, e, {3.0f, 0.0f, 0.0f, 1.0f, 1.0f});
}
