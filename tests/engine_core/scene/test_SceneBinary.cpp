#include <gtest/gtest.h>
#include <cstring>
#include "gw/HierarchyManager.hpp"
#include "gw/scene/SceneBinary.hpp"
#include "scene/SceneTestFixtures.hpp"

TEST(SceneBinary, EmptyWorldRoundTrips) {
    gw::World world;
    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);

    EXPECT_TRUE(result.ok);
    EXPECT_TRUE(result.errors.empty());
    EXPECT_TRUE(loaded.allEntities().empty());
}

TEST(SceneBinary, EntityWithZeroComponentsIsPreservedAlongsideOthers) {
    gw::World world;
    world.createEntity();
    gw::Entity withComponent = world.createEntity();
    world.addComponent<Tag>(withComponent, Tag{5});

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    ASSERT_GE(bytes.size(), 12u);
    uint32_t entityCount = 0;
    std::memcpy(&entityCount, bytes.data() + 8, sizeof(entityCount));
    EXPECT_EQ(entityCount, 2u);

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    EXPECT_TRUE(result.ok);
    EXPECT_TRUE(result.errors.empty());

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 2u);
    EXPECT_EQ(loaded.getComponent<Tag>(entities[0]), nullptr);
    Tag* tag = loaded.getComponent<Tag>(entities[1]);
    ASSERT_NE(tag, nullptr);
    EXPECT_EQ(tag->value, 5);
}

TEST(SceneBinary, RoundTripReproducesFieldValues) {
    gw::World world;
    gw::Entity parent = world.createEntity();
    world.addComponent<Transform>(parent, Transform{1.0f, 2.0f});

    gw::Entity child = world.createEntity();
    world.addComponent<Transform>(child, Transform{3.5f, -4.5f});
    world.addComponent<Hierarchy>(child, Hierarchy{parent});
    world.addComponent<Tag>(child, Tag{42});

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 2u);

    gw::Entity newParent{}, newChild{};
    for (gw::Entity e : entities) {
        if (loaded.getComponent<Hierarchy>(e) != nullptr) newChild = e;
        else newParent = e;
    }

    Transform* parentTransform = loaded.getComponent<Transform>(newParent);
    ASSERT_NE(parentTransform, nullptr);
    EXPECT_FLOAT_EQ(parentTransform->x, 1.0f);
    EXPECT_FLOAT_EQ(parentTransform->y, 2.0f);

    Transform* childTransform = loaded.getComponent<Transform>(newChild);
    ASSERT_NE(childTransform, nullptr);
    EXPECT_FLOAT_EQ(childTransform->x, 3.5f);
    EXPECT_FLOAT_EQ(childTransform->y, -4.5f);

    Tag* tag = loaded.getComponent<Tag>(newChild);
    ASSERT_NE(tag, nullptr);
    EXPECT_EQ(tag->value, 42);
}

TEST(SceneBinary, EntityReferenceSurvivesRemap) {
    gw::World world;
    gw::Entity gapA = world.createEntity();
    gw::Entity gapB = world.createEntity();
    gw::Entity parent = world.createEntity();
    world.addComponent<Tag>(parent, Tag{1});
    gw::Entity child = world.createEntity();
    world.addComponent<Hierarchy>(child, Hierarchy{parent});
    world.destroyEntity(gapA);
    world.destroyEntity(gapB);

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 2u);

    gw::Entity newParent{}, newChild{};
    for (gw::Entity e : entities) {
        if (loaded.getComponent<Hierarchy>(e) != nullptr) newChild = e;
        else newParent = e;
    }

    Hierarchy* hierarchy = loaded.getComponent<Hierarchy>(newChild);
    ASSERT_NE(hierarchy, nullptr);
    EXPECT_EQ(hierarchy->parent, newParent);
    EXPECT_NE(hierarchy->parent.id, parent.id);
}

TEST(SceneBinary, DanglingParentReferenceBecomesInvalidEntity) {
    gw::World world;
    gw::Entity child = world.createEntity();
    world.addComponent<Hierarchy>(child, Hierarchy{gw::Entity{999, 0}});

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 1u);

    Hierarchy* hierarchy = loaded.getComponent<Hierarchy>(entities[0]);
    ASSERT_NE(hierarchy, nullptr);
    EXPECT_EQ(hierarchy->parent, gw::kInvalidEntity);
}

TEST(SceneBinary, UnknownComponentTypeNameReportsErrorButKeepsEntity) {
    gw::World world;
    gw::Entity e = world.createEntity();
    world.addComponent<Transform>(e, Transform{1.0f, 1.0f});
    world.addComponent<Tag>(e, Tag{7});

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    std::vector<gw::SceneComponentBinding> reducedBindings{GW_SCENE_BINDING(Transform), GW_SCENE_BINDING(Hierarchy)};

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, reducedBindings, bytes);

    EXPECT_FALSE(result.ok);
    ASSERT_FALSE(result.errors.empty());

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 1u);
    Transform* transform = loaded.getComponent<Transform>(entities[0]);
    ASSERT_NE(transform, nullptr);
    EXPECT_FLOAT_EQ(transform->x, 1.0f);
}

TEST(SceneBinary, MalformedDataReportsErrorWithoutCrashing) {
    gw::World loaded;
    auto& registry = gw::ReflectionRegistry::instance();

    std::vector<uint8_t> garbage{0x01, 0x02, 0x03};
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), garbage);

    EXPECT_FALSE(result.ok);
    ASSERT_FALSE(result.errors.empty());
    EXPECT_TRUE(loaded.allEntities().empty());
}

TEST(SceneBinary, TruncatedComponentDataReportsError) {
    gw::World world;
    gw::Entity e = world.createEntity();
    world.addComponent<Transform>(e, Transform{1.0f, 1.0f});

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());
    bytes.resize(bytes.size() - 2);

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);

    EXPECT_FALSE(result.ok);
    ASSERT_FALSE(result.errors.empty());
}

TEST(SceneBinary, SingletonRoundTripsFieldValues) {
    gw::World world;
    world.singleton<Transform>() = Transform{9.0f, -1.5f};

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);

    ASSERT_TRUE(loaded.hasSingleton<Transform>());
    Transform& t = loaded.singleton<Transform>();
    EXPECT_FLOAT_EQ(t.x, 9.0f);
    EXPECT_FLOAT_EQ(t.y, -1.5f);
}

TEST(SceneBinary, WorldWithoutSingletonsRoundTripsCleanly) {
    gw::World world;
    world.createEntity();

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);
    EXPECT_FALSE(loaded.hasSingleton<Transform>());
    EXPECT_FALSE(loaded.hasSingleton<Tag>());
}

TEST(SceneBinary, SingletonEntityReferenceSurvivesRemap) {
    gw::World world;
    gw::Entity parent = world.createEntity();
    world.addComponent<Tag>(parent, Tag{1});
    world.singleton<Hierarchy>() = Hierarchy{parent};

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, testBindings(), bytes);
    ASSERT_TRUE(result.ok);

    auto entities = loaded.allEntities();
    ASSERT_EQ(entities.size(), 1u);
    Hierarchy& h = loaded.singleton<Hierarchy>();
    EXPECT_EQ(h.parent, entities[0]);
}

TEST(SceneBinary, UnknownSingletonTypeNameReportsError) {
    gw::World world;
    world.singleton<Transform>() = Transform{2.0f, 3.0f};

    auto& registry = gw::ReflectionRegistry::instance();
    auto bytes = gw::serialize_scene_binary(world, registry, testBindings());

    std::vector<gw::SceneComponentBinding> reducedBindings{GW_SCENE_BINDING(Hierarchy), GW_SCENE_BINDING(Tag)};

    gw::World loaded;
    auto result = gw::deserialize_scene_binary(loaded, registry, reducedBindings, bytes);

    EXPECT_FALSE(result.ok);
    ASSERT_FALSE(result.errors.empty());
}

namespace {

std::vector<gw::SceneComponentBinding> treeBindings() {
    return {{std::type_index(typeid(gw::Hierarchy)), "gw::Hierarchy"}};
}

} // namespace

TEST(SceneBinary, RoundTripPreservesSiblingOrderAndLinks) {
    gw::World world;
    const gw::Entity first = world.createEntity();
    const gw::Entity second = world.createEntity();
    const gw::Entity third = world.createEntity();
    const gw::Entity owner = world.createEntity();
    gw::HierarchyManager hierarchy(world);
    ASSERT_TRUE(hierarchy.setParent(third, owner));
    ASSERT_TRUE(hierarchy.setParent(first, owner));
    ASSERT_TRUE(hierarchy.setParent(second, owner, first));

    auto& registry = gw::ReflectionRegistry::instance();
    const auto data = gw::serialize_scene_binary(world, registry, treeBindings());
    gw::World loaded;
    ASSERT_TRUE(gw::deserialize_scene_binary(loaded, registry, treeBindings(), data).ok);

    const std::vector<gw::Entity> order = gw::HierarchyManager::depthFirstOrder(loaded);
    ASSERT_EQ(order.size(), 4u);
    EXPECT_EQ(gw::HierarchyManager::childrenOf(loaded, order[0]),
              (std::vector<gw::Entity>{order[1], order[2], order[3]}));
    EXPECT_EQ(loaded.getComponent<gw::Hierarchy>(order[0])->lastChild, order[3]);
    EXPECT_EQ(loaded.getComponent<gw::Hierarchy>(order[2])->prevSibling, order[1]);
    EXPECT_EQ(gw::serialize_scene_binary(loaded, registry, treeBindings()).size(), data.size());
}

TEST(SceneBinary, RoundTripPreservesADeepChain) {
    gw::World world;
    gw::HierarchyManager hierarchy(world);
    gw::Entity tail = world.createEntity();
    for (int i = 0; i < 200; ++i) {
        const gw::Entity owner = world.createEntity();
        ASSERT_TRUE(hierarchy.setParent(tail, owner));
        tail = owner;
    }

    auto& registry = gw::ReflectionRegistry::instance();
    const auto data = gw::serialize_scene_binary(world, registry, treeBindings());
    gw::World loaded;
    ASSERT_TRUE(gw::deserialize_scene_binary(loaded, registry, treeBindings(), data).ok);

    const std::vector<gw::Entity> order = gw::HierarchyManager::depthFirstOrder(loaded);
    ASSERT_EQ(order.size(), 201u);
    for (size_t i = 1; i < order.size(); ++i) {
        EXPECT_EQ(gw::HierarchyManager::parentOf(loaded, order[i]), order[i - 1]);
    }
}
