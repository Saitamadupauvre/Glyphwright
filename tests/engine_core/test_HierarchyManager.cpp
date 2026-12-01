#include <gtest/gtest.h>
#include <typeindex>
#include <vector>
#include "gw/HierarchyManager.hpp"

namespace {

using Entities = std::vector<gw::Entity>;

class HierarchyManagerTest : public ::testing::Test {
protected:
    HierarchyManagerTest() {
        root = world.createEntity();
        a = world.createEntity();
        b = world.createEntity();
        c = world.createEntity();
    }

    void adoptAll() {
        ASSERT_TRUE(hierarchy.setParent(a, root));
        ASSERT_TRUE(hierarchy.setParent(b, root));
        ASSERT_TRUE(hierarchy.setParent(c, root));
    }

    Entities children(gw::Entity e) const { return gw::HierarchyManager::childrenOf(world, e); }
    gw::Entity parent(gw::Entity e) const { return gw::HierarchyManager::parentOf(world, e); }
    gw::Hierarchy links(gw::Entity e) { return *world.getComponent<gw::Hierarchy>(e); }

    void expectConsistent(gw::Entity owner, const Entities& expected) {
        ASSERT_EQ(children(owner), expected);
        const gw::Hierarchy node = links(owner);
        EXPECT_EQ(node.firstChild, expected.empty() ? gw::kInvalidEntity : expected.front());
        EXPECT_EQ(node.lastChild, expected.empty() ? gw::kInvalidEntity : expected.back());
        for (size_t i = 0; i < expected.size(); ++i) {
            const gw::Hierarchy child = links(expected[i]);
            EXPECT_EQ(child.parent, owner);
            EXPECT_EQ(child.prevSibling, i == 0 ? gw::kInvalidEntity : expected[i - 1]);
            EXPECT_EQ(child.nextSibling, i + 1 == expected.size() ? gw::kInvalidEntity : expected[i + 1]);
        }
    }

    void expectDetached(gw::Entity e) {
        const gw::Hierarchy node = links(e);
        EXPECT_EQ(node.parent, gw::kInvalidEntity);
        EXPECT_EQ(node.prevSibling, gw::kInvalidEntity);
        EXPECT_EQ(node.nextSibling, gw::kInvalidEntity);
    }

    gw::World world;
    gw::HierarchyManager hierarchy{world};
    gw::Entity root;
    gw::Entity a;
    gw::Entity b;
    gw::Entity c;
};

} // namespace

TEST_F(HierarchyManagerTest, ChildrenAreAppendedInOrder) {
    adoptAll();
    expectConsistent(root, {a, b, c});
}

TEST_F(HierarchyManagerTest, AnEntityWithoutAHierarchyHasNoParentOrChildren) {
    EXPECT_EQ(parent(a), gw::kInvalidEntity);
    EXPECT_TRUE(children(a).empty());
    EXPECT_TRUE(children(gw::kInvalidEntity).empty());
}

TEST_F(HierarchyManagerTest, AChildCanBeInsertedBeforeTheFirstOrAMiddleSibling) {
    ASSERT_TRUE(hierarchy.setParent(c, root));
    ASSERT_TRUE(hierarchy.setParent(a, root, c));
    ASSERT_TRUE(hierarchy.setParent(b, root, c));
    expectConsistent(root, {a, b, c});
}

TEST_F(HierarchyManagerTest, SiblingsCanBeReordered) {
    adoptAll();
    ASSERT_TRUE(hierarchy.setParent(c, root, a));
    expectConsistent(root, {c, a, b});
    ASSERT_TRUE(hierarchy.setParent(c, root));
    expectConsistent(root, {a, b, c});
}

TEST_F(HierarchyManagerTest, ReparentingMovesBetweenLists) {
    adoptAll();
    ASSERT_TRUE(hierarchy.setParent(b, a));
    expectConsistent(root, {a, c});
    expectConsistent(a, {b});
}

TEST_F(HierarchyManagerTest, RepeatingTheSameReparentKeepsOneEntry) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    ASSERT_TRUE(hierarchy.setParent(a, root));
    expectConsistent(root, {a});
}

TEST_F(HierarchyManagerTest, SelfAndDescendantParentsAreRejected) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    ASSERT_TRUE(hierarchy.setParent(b, a));
    EXPECT_FALSE(hierarchy.setParent(root, root));
    EXPECT_FALSE(hierarchy.setParent(root, a));
    EXPECT_FALSE(hierarchy.setParent(root, b));
    expectConsistent(root, {a});
    expectConsistent(a, {b});
    EXPECT_EQ(parent(root), gw::kInvalidEntity);
}

TEST_F(HierarchyManagerTest, DeadAndInvalidEntitiesAreRejected) {
    const gw::Entity dead = world.createEntity();
    world.destroyEntity(dead);
    ASSERT_TRUE(hierarchy.setParent(a, root));

    EXPECT_FALSE(hierarchy.setParent(a, dead));
    EXPECT_FALSE(hierarchy.setParent(a, gw::Entity{999, 0}));
    EXPECT_FALSE(hierarchy.setParent(dead, root));
    EXPECT_FALSE(hierarchy.setParent(gw::kInvalidEntity, root));
    expectConsistent(root, {a});
}

TEST_F(HierarchyManagerTest, AnInvalidBeforeSiblingIsRejected) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    EXPECT_FALSE(hierarchy.setParent(b, root, c));
    EXPECT_FALSE(hierarchy.setParent(a, root, a));
    EXPECT_FALSE(hierarchy.setParent(b, gw::kInvalidEntity, a));
    expectConsistent(root, {a});
}

TEST_F(HierarchyManagerTest, AnInvalidParentDetaches) {
    adoptAll();
    ASSERT_TRUE(hierarchy.setParent(b, gw::kInvalidEntity));
    expectConsistent(root, {a, c});
    expectDetached(b);
}

TEST_F(HierarchyManagerTest, DetachingTheFirstChildUpdatesTheHead) {
    adoptAll();
    hierarchy.detach(a);
    expectConsistent(root, {b, c});
    expectDetached(a);
}

TEST_F(HierarchyManagerTest, DetachingAMiddleChildJoinsItsNeighbours) {
    adoptAll();
    hierarchy.detach(b);
    expectConsistent(root, {a, c});
    expectDetached(b);
}

TEST_F(HierarchyManagerTest, DetachingTheLastChildUpdatesTheTail) {
    adoptAll();
    hierarchy.detach(c);
    expectConsistent(root, {a, b});
    expectDetached(c);
}

TEST_F(HierarchyManagerTest, DetachingTheOnlyChildEmptiesTheListAndCanBeRepeated) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    hierarchy.detach(a);
    hierarchy.detach(a);
    hierarchy.detach(b);
    expectConsistent(root, {});
}

TEST_F(HierarchyManagerTest, DestroyingAChildKeepsTheSiblingsLinked) {
    adoptAll();
    world.destroyEntity(b);
    expectConsistent(root, {a, c});
    world.destroyEntity(a);
    expectConsistent(root, {c});
    world.destroyEntity(c);
    expectConsistent(root, {});
}

TEST_F(HierarchyManagerTest, DestroyingAParentDestroysItsSubtreeOnly) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    ASSERT_TRUE(hierarchy.setParent(b, a));
    world.destroyEntity(a);
    EXPECT_FALSE(world.isAlive(a));
    EXPECT_FALSE(world.isAlive(b));
    EXPECT_TRUE(world.isAlive(c));
    EXPECT_EQ(world.aliveCount(), 2u);
    expectConsistent(root, {});
}

TEST_F(HierarchyManagerTest, DestroyingTwiceIsHarmless) {
    adoptAll();
    world.destroyEntity(root);
    world.destroyEntity(root);
    world.destroyEntity(a);
    EXPECT_EQ(world.aliveCount(), 0u);
}

TEST_F(HierarchyManagerTest, RemovingTheComponentDetachesAndOrphansTheChildren) {
    ASSERT_TRUE(hierarchy.setParent(a, root));
    ASSERT_TRUE(hierarchy.setParent(b, a));
    ASSERT_TRUE(hierarchy.setParent(c, root));
    world.removeComponent<gw::Hierarchy>(a);
    expectConsistent(root, {c});
    expectDetached(b);
    EXPECT_EQ(world.getComponent<gw::Hierarchy>(a), nullptr);
}

TEST_F(HierarchyManagerTest, RawRemovalKeepsTheTreeConsistentToo) {
    adoptAll();
    world.removeComponentRaw(b, std::type_index(typeid(gw::Hierarchy)));
    expectConsistent(root, {a, c});
}

TEST_F(HierarchyManagerTest, DeepChainsAreTraversedRejectedAndDestroyed) {
    constexpr int kDepth = 2000;
    gw::Entity tail = root;
    Entities chain{root};
    for (int i = 0; i < kDepth; ++i) {
        const gw::Entity next = world.createEntity();
        ASSERT_TRUE(hierarchy.setParent(next, tail));
        chain.push_back(next);
        tail = next;
    }
    EXPECT_EQ(gw::HierarchyManager::subtreeOf(world, root), chain);
    EXPECT_TRUE(gw::HierarchyManager::isDescendantOf(world, tail, root));
    EXPECT_FALSE(hierarchy.setParent(root, tail));
    world.destroyEntity(root);
    EXPECT_EQ(world.aliveCount(), 3u);
}

TEST_F(HierarchyManagerTest, DepthFirstOrderFollowsSiblingOrder) {
    ASSERT_TRUE(hierarchy.setParent(c, root));
    ASSERT_TRUE(hierarchy.setParent(a, root));
    ASSERT_TRUE(hierarchy.setParent(b, c));
    EXPECT_EQ(gw::HierarchyManager::depthFirstOrder(world), (Entities{root, c, b, a}));
}

TEST_F(HierarchyManagerTest, DepthFirstOrderNeverDropsAnUnlinkedEntity) {
    world.addComponent<gw::Hierarchy>(a, gw::Hierarchy{root});
    const Entities order = gw::HierarchyManager::depthFirstOrder(world);
    EXPECT_EQ(order, (Entities{root, b, c, a}));
}

TEST_F(HierarchyManagerTest, RebuildCreatesTheLinksFromParentsInTheGivenOrder) {
    world.addComponent<gw::Hierarchy>(b, gw::Hierarchy{root});
    world.addComponent<gw::Hierarchy>(a, gw::Hierarchy{root});
    hierarchy.rebuild({b, a});
    expectConsistent(root, {b, a});
}

TEST_F(HierarchyManagerTest, RebuildBreaksCyclesAndDeadParents) {
    world.addComponent<gw::Hierarchy>(a, gw::Hierarchy{b});
    world.addComponent<gw::Hierarchy>(b, gw::Hierarchy{a});
    world.addComponent<gw::Hierarchy>(c, gw::Hierarchy{gw::Entity{999, 0}});
    hierarchy.rebuild({a, b, c});
    EXPECT_EQ(parent(a), b);
    EXPECT_EQ(parent(b), gw::kInvalidEntity);
    EXPECT_EQ(parent(c), gw::kInvalidEntity);
    expectConsistent(b, {a});
}

TEST_F(HierarchyManagerTest, ReparentingChangesTheWorldRevision) {
    const uint64_t before = world.revision();
    ASSERT_TRUE(hierarchy.setParent(a, root));
    const uint64_t linked = world.revision();
    EXPECT_GT(linked, before);
    hierarchy.detach(a);
    EXPECT_GT(world.revision(), linked);
}
