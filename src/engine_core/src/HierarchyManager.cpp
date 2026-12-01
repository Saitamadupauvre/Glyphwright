#include "gw/HierarchyManager.hpp"
#include <cstdint>
#include <typeindex>
#include <unordered_set>

namespace gw {

namespace {

const Hierarchy* read_hierarchy(const World& world, Entity e) {
    return static_cast<const Hierarchy*>(world.getComponentRaw(e, std::type_index(typeid(Hierarchy))));
}

void append_subtree(const World& world, Entity root, std::unordered_set<uint32_t>& visited,
                    std::vector<Entity>& out) {
    std::vector<Entity> pending{root};
    while (!pending.empty()) {
        const Entity current = pending.back();
        pending.pop_back();
        if (!visited.insert(current.id).second) continue;
        out.push_back(current);
        const std::vector<Entity> children = HierarchyManager::childrenOf(world, current);
        pending.insert(pending.end(), children.rbegin(), children.rend());
    }
}

} // namespace

bool HierarchyManager::canSetParent(Entity child, Entity parent, Entity beforeSibling) const {
    if (!_world.isAlive(child)) return false;
    if (parent == kInvalidEntity) return beforeSibling == kInvalidEntity;
    if (!_world.isAlive(parent) || parent == child || isDescendantOf(_world, parent, child)) return false;
    if (beforeSibling == kInvalidEntity) return true;
    return beforeSibling != child && _world.isAlive(beforeSibling) && parentOf(_world, beforeSibling) == parent;
}

bool HierarchyManager::setParent(Entity child, Entity parent, Entity beforeSibling) {
    if (!canSetParent(child, parent, beforeSibling)) return false;
    detach(child);
    if (parent == kInvalidEntity) return true;

    ensure(child);
    ensure(parent);
    Hierarchy& node = *find(child);
    Hierarchy& owner = *find(parent);

    node.parent = parent;
    node.nextSibling = beforeSibling;
    if (beforeSibling == kInvalidEntity) {
        node.prevSibling = owner.lastChild;
        owner.lastChild = child;
    } else {
        Hierarchy& next = *find(beforeSibling);
        node.prevSibling = next.prevSibling;
        next.prevSibling = child;
    }
    if (Hierarchy* previous = find(node.prevSibling)) {
        previous->nextSibling = child;
    } else {
        owner.firstChild = child;
    }
    ++_world._revision;
    return true;
}

void HierarchyManager::detach(Entity child) {
    Hierarchy* node = find(child);
    if (node == nullptr || node->parent == kInvalidEntity) return;

    Hierarchy* owner = find(node->parent);
    if (Hierarchy* previous = find(node->prevSibling)) {
        previous->nextSibling = node->nextSibling;
    } else if (owner != nullptr && owner->firstChild == child) {
        owner->firstChild = node->nextSibling;
    }
    if (Hierarchy* next = find(node->nextSibling)) {
        next->prevSibling = node->prevSibling;
    } else if (owner != nullptr && owner->lastChild == child) {
        owner->lastChild = node->prevSibling;
    }
    node->parent = kInvalidEntity;
    node->prevSibling = kInvalidEntity;
    node->nextSibling = kInvalidEntity;
    ++_world._revision;
}

void HierarchyManager::detachChildren(Entity parent) {
    for (const Entity child : childrenOf(_world, parent)) detach(child);
}

void HierarchyManager::rebuild(const std::vector<Entity>& order) {
    struct Link {
        Entity child;
        Entity parent;
    };
    std::vector<Link> links;
    for (const Entity e : order) {
        Hierarchy* node = find(e);
        if (node == nullptr) continue;
        links.push_back(Link{e, node->parent});
        *node = Hierarchy{};
    }
    for (const Link& link : links) {
        if (link.parent != kInvalidEntity) setParent(link.child, link.parent);
    }
    ++_world._revision;
}

Entity HierarchyManager::parentOf(const World& world, Entity e) {
    const Hierarchy* node = read_hierarchy(world, e);
    return node == nullptr ? kInvalidEntity : node->parent;
}

Entity HierarchyManager::nextSiblingOf(const World& world, Entity e) {
    const Hierarchy* node = read_hierarchy(world, e);
    return node == nullptr ? kInvalidEntity : node->nextSibling;
}

std::vector<Entity> HierarchyManager::childrenOf(const World& world, Entity e) {
    std::vector<Entity> children;
    const Hierarchy* node = read_hierarchy(world, e);
    if (node == nullptr) return children;
    for (Entity child = node->firstChild; child != kInvalidEntity && children.size() < world.aliveCount();
         child = nextSiblingOf(world, child)) {
        if (read_hierarchy(world, child) == nullptr) break;
        children.push_back(child);
    }
    return children;
}

bool HierarchyManager::isDescendantOf(const World& world, Entity e, Entity ancestor) {
    Entity current = parentOf(world, e);
    for (size_t step = 0; current != kInvalidEntity && step < world.aliveCount(); ++step) {
        if (current == ancestor) return true;
        current = parentOf(world, current);
    }
    return false;
}

std::vector<Entity> HierarchyManager::subtreeOf(const World& world, Entity e) {
    std::vector<Entity> result;
    if (!world.isAlive(e)) return result;
    std::unordered_set<uint32_t> visited;
    append_subtree(world, e, visited, result);
    return result;
}

std::vector<Entity> HierarchyManager::depthFirstOrder(const World& world) {
    const std::vector<Entity> entities = world.allEntities();
    std::vector<Entity> result;
    result.reserve(entities.size());
    std::unordered_set<uint32_t> visited;
    visited.reserve(entities.size());
    for (const Entity e : entities) {
        if (!world.isAlive(parentOf(world, e))) append_subtree(world, e, visited, result);
    }
    for (const Entity e : entities) append_subtree(world, e, visited, result);
    return result;
}

Hierarchy& HierarchyManager::ensure(Entity e) {
    if (Hierarchy* existing = find(e)) return *existing;
    return _world.addComponent<Hierarchy>(e, Hierarchy{});
}

Hierarchy* HierarchyManager::find(Entity e) { return _world.getComponent<Hierarchy>(e); }

} // namespace gw
