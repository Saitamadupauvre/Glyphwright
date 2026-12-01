#include "gw/World.hpp"
#include "gw/HierarchyManager.hpp"
#include <algorithm>

namespace gw {

World::~World() { destroySingletons(); }

void World::destroySingletons() {
    for (auto& [type, destroy] : _singletonDestructors) {
        auto it = _singletonPools.find(type);
        if (it == _singletonPools.end()) continue;
        void* slot = it->second.get(kSingletonSlot);
        if (slot != nullptr) destroy(slot);
    }
    _singletonDestructors.clear();
}

void World::removeSingletonRaw(std::type_index type) {
    auto it = _singletonPools.find(type);
    if (it == _singletonPools.end()) return;
    void* slot = it->second.get(kSingletonSlot);
    if (slot == nullptr) return;
    auto dtor = _singletonDestructors.find(type);
    if (dtor != _singletonDestructors.end()) {
        dtor->second(slot);
        _singletonDestructors.erase(dtor);
    }
    it->second.remove(kSingletonSlot);
}

void World::clear() {
    destroySingletons();
    _pools.clear();
    _singletonPools.clear();
    _nextEntityId = 1;
    _aliveCount = 0;
    _generations.assign(1, 0);
    _alive.assign(1, 0);
    _freeIds.clear();
    ++_revision;
}

Entity World::createEntity() {
    uint32_t id;
    if (!_freeIds.empty()) {
        id = _freeIds.back();
        _freeIds.pop_back();
    } else {
        id = _nextEntityId++;
        _generations.resize(static_cast<size_t>(id) + 1, 0);
        _alive.resize(static_cast<size_t>(id) + 1, 0);
    }
    _alive[id] = 1;
    ++_aliveCount;
    ++_revision;
    return Entity{id, _generations[id]};
}

bool World::restoreEntity(Entity e) {
    if (e.id == 0) return false;
    if (e.id < _nextEntityId) {
        if (_alive[e.id] != 0) return false;
        _freeIds.erase(std::remove(_freeIds.begin(), _freeIds.end(), e.id), _freeIds.end());
    } else {
        for (uint32_t id = _nextEntityId; id < e.id; ++id) _freeIds.push_back(id);
        _nextEntityId = e.id + 1;
        _generations.resize(static_cast<size_t>(e.id) + 1, 0);
        _alive.resize(static_cast<size_t>(e.id) + 1, 0);
    }
    _generations[e.id] = e.generation;
    _alive[e.id] = 1;
    ++_aliveCount;
    ++_revision;
    return true;
}

bool World::isAlive(Entity e) const {
    return e.id != 0 && e.id < _alive.size() && _alive[e.id] != 0 && _generations[e.id] == e.generation;
}

void World::destroyEntity(Entity e) {
    if (!isAlive(e)) return;
    const std::vector<Entity> doomed = HierarchyManager::subtreeOf(*this, e);
    HierarchyManager(*this).detach(e);
    for (auto it = doomed.rbegin(); it != doomed.rend(); ++it) releaseEntity(*it);
}

void World::unlinkHierarchy(Entity e) {
    HierarchyManager hierarchy(*this);
    hierarchy.detachChildren(e);
    hierarchy.detach(e);
}

void World::releaseEntity(Entity e) {
    for (auto& [type, pool] : _pools) {
        pool.remove(e);
    }
    _alive[e.id] = 0;
    ++_generations[e.id];
    _freeIds.push_back(e.id);
    --_aliveCount;
    ++_revision;
}

} // namespace gw
