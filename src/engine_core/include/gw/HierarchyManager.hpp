#pragma once
#include <vector>
#include "gw/Entity.hpp"
#include "gw/Hierarchy.hpp"
#include "gw/World.hpp"

namespace gw {

class HierarchyManager {
public:
    explicit HierarchyManager(World& world) : _world(world) {}

    bool canSetParent(Entity child, Entity parent, Entity beforeSibling = kInvalidEntity) const;
    bool setParent(Entity child, Entity parent, Entity beforeSibling = kInvalidEntity);
    void detach(Entity child);
    void detachChildren(Entity parent);
    void rebuild(const std::vector<Entity>& order);

    static Entity parentOf(const World& world, Entity e);
    static Entity nextSiblingOf(const World& world, Entity e);
    static std::vector<Entity> childrenOf(const World& world, Entity e);
    static bool isDescendantOf(const World& world, Entity e, Entity ancestor);
    static std::vector<Entity> subtreeOf(const World& world, Entity e);
    static std::vector<Entity> depthFirstOrder(const World& world);

private:
    Hierarchy& ensure(Entity e);
    Hierarchy* find(Entity e);

    World& _world;
};

} // namespace gw
