#include <gtest/gtest.h>
#include "gw/HierarchyManager.hpp"
#include "gw/editor/model/EntityListModel.hpp"

namespace {
struct Position {
    float x;
    float y;
};
} // namespace

TEST(EntityListModel, EmptyWorldYieldsOnlyWorldRow) {
    gw::World world;
    auto list = gw::editor::buildEntityList(world);
    ASSERT_EQ(list.size(), 1u);
    EXPECT_TRUE(list[0].isWorld);
    EXPECT_EQ(list[0].label, "World");
    EXPECT_EQ(list[0].entity, gw::kInvalidEntity);
}

TEST(EntityListModel, ComponentlessEntityIsListedAfterWorldRow) {
    gw::World world;
    gw::Entity e = world.createEntity();
    auto list = gw::editor::buildEntityList(world);
    ASSERT_EQ(list.size(), 2u);
    EXPECT_TRUE(list[0].isWorld);
    EXPECT_EQ(list[1].entity, e);
}

TEST(EntityListModel, DestroyedEntityDisappearsFromList) {
    gw::World world;
    gw::Entity e = world.createEntity();
    world.destroyEntity(e);
    auto list = gw::editor::buildEntityList(world);
    ASSERT_EQ(list.size(), 1u);
    EXPECT_TRUE(list[0].isWorld);
}

TEST(EntityListModel, EntitiesWithComponentsAreListedAfterWorldRow) {
    gw::World world;
    gw::Entity a = world.createEntity();
    gw::Entity b = world.createEntity();
    world.addComponent<Position>(a, Position{1.0f, 1.0f});
    world.addComponent<Position>(b, Position{2.0f, 2.0f});

    auto list = gw::editor::buildEntityList(world);
    ASSERT_EQ(list.size(), 3u);
    EXPECT_TRUE(list[0].isWorld);
    EXPECT_EQ(list[1].entity, a);
    EXPECT_EQ(list[1].label, "Entity " + std::to_string(a.id));
    EXPECT_FALSE(list[1].isWorld);
    EXPECT_EQ(list[2].entity, b);
    EXPECT_EQ(list[2].label, "Entity " + std::to_string(b.id));
    EXPECT_FALSE(list[2].isWorld);
}

TEST(EntityListModel, ChildrenFollowTheirParentInSiblingOrderWithDepth) {
    gw::World world;
    const gw::Entity first = world.createEntity();
    const gw::Entity second = world.createEntity();
    const gw::Entity owner = world.createEntity();
    const gw::Entity leaf = world.createEntity();
    gw::HierarchyManager hierarchy(world);
    ASSERT_TRUE(hierarchy.setParent(second, owner));
    ASSERT_TRUE(hierarchy.setParent(first, owner));
    ASSERT_TRUE(hierarchy.setParent(leaf, second));

    const auto list = gw::editor::buildEntityList(world);
    ASSERT_EQ(list.size(), 5u);
    const std::vector<gw::Entity> expected{owner, second, leaf, first};
    const std::vector<int> depths{0, 1, 2, 1};
    const std::vector<bool> parents{true, true, false, false};
    for (size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(list[i + 1].entity, expected[i]);
        EXPECT_EQ(list[i + 1].depth, depths[i]);
        EXPECT_EQ(list[i + 1].hasChildren, parents[i]);
    }
}
