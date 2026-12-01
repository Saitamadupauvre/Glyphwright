#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include "gw/ComponentPool.hpp"
#include "gw/ComponentView.hpp"
#include "gw/Entity.hpp"
#include "gw/Hierarchy.hpp"

namespace gw {

class World {
public:
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    World(World&&) = default;
    World& operator=(World&&) = delete;
    ~World();

    void clear();

    Entity createEntity();
    void destroyEntity(Entity e);
    bool restoreEntity(Entity e);
    bool isAlive(Entity e) const;
    size_t aliveCount() const { return _aliveCount; }
    uint64_t revision() const { return _revision; }

    template <typename T>
    T& addComponent(Entity e, T value) {
        if (!isAlive(e)) throw std::invalid_argument("addComponent on a dead or invalid entity");
        ComponentPool& pool = poolFor<T>();
        void* slot = pool.emplace(e);
        std::memcpy(slot, &value, sizeof(T));
        return *static_cast<T*>(slot);
    }

    template <typename T>
    T* getComponent(Entity e) {
        auto it = _pools.find(std::type_index(typeid(T)));
        if (it == _pools.end()) return nullptr;
        return static_cast<T*>(it->second.get(e));
    }

    template <typename T>
    void removeComponent(Entity e) {
        if constexpr (std::is_same_v<T, Hierarchy>) unlinkHierarchy(e);
        poolFor<T>().remove(e);
    }

    template <typename T>
    const std::vector<Entity>& each() const {
        static const std::vector<Entity> kEmpty;
        auto it = _pools.find(std::type_index(typeid(T)));
        if (it == _pools.end()) return kEmpty;
        return it->second.entities();
    }

    template <typename... Ts>
    ComponentView<Ts...> view() {
        std::array<ComponentPool*, sizeof...(Ts)> pools{};
        bool ok = true;
        size_t i = 0;
        ((tryAssignPool<Ts>(pools[i++], ok)), ...);
        if (!ok) return ComponentView<Ts...>();
        return ComponentView<Ts...>(pools);
    }

    template <typename... Ts, typename Fn>
    void each(Fn&& fn) {
        for (auto tuple : view<Ts...>()) {
            std::apply(fn, tuple);
        }
    }

    std::vector<std::type_index> componentTypesOf(Entity e) const {
        std::vector<std::type_index> types;
        for (const auto& [type, pool] : _pools) {
            if (pool.get(e) != nullptr) types.push_back(type);
        }
        return types;
    }

    std::vector<Entity> allEntities() const {
        std::vector<Entity> result;
        result.reserve(_aliveCount);
        for (uint32_t id = 1; id < _alive.size(); ++id) {
            if (_alive[id]) result.push_back(Entity{id, _generations[id]});
        }
        return result;
    }

    template <typename T>
    T& singleton() {
        auto key = std::type_index(typeid(T));
        auto it = _singletonPools.find(key);
        if (it == _singletonPools.end()) {
            it = _singletonPools.emplace(key, ComponentPool(sizeof(T), alignof(T))).first;
        }
        void* existing = it->second.get(kSingletonSlot);
        if (existing != nullptr) return *static_cast<T*>(existing);
        void* slot = it->second.emplace(kSingletonSlot);
        new (slot) T();
        if constexpr (!std::is_trivially_destructible_v<T>) {
            _singletonDestructors[key] = [](void* p) { static_cast<T*>(p)->~T(); };
        }
        return *static_cast<T*>(slot);
    }

    template <typename T>
    bool hasSingleton() const {
        auto it = _singletonPools.find(std::type_index(typeid(T)));
        return it != _singletonPools.end() && it->second.get(kSingletonSlot) != nullptr;
    }

    template <typename T>
    void removeSingleton() {
        removeSingletonRaw(std::type_index(typeid(T)));
    }

    void* singletonRaw(std::type_index type, size_t size, size_t align) {
        auto it = _singletonPools.find(type);
        if (it == _singletonPools.end()) {
            it = _singletonPools.emplace(type, ComponentPool(size, align)).first;
        }
        void* existing = it->second.get(kSingletonSlot);
        if (existing != nullptr) return existing;
        void* slot = it->second.emplace(kSingletonSlot);
        std::memset(slot, 0, size);
        return slot;
    }

    void* getSingletonRaw(std::type_index type) {
        auto it = _singletonPools.find(type);
        if (it == _singletonPools.end()) return nullptr;
        return it->second.get(kSingletonSlot);
    }

    const void* getSingletonRaw(std::type_index type) const {
        auto it = _singletonPools.find(type);
        if (it == _singletonPools.end()) return nullptr;
        return it->second.get(kSingletonSlot);
    }

    std::vector<std::type_index> singletonTypes() const {
        std::vector<std::type_index> types;
        for (const auto& [type, pool] : _singletonPools) {
            if (pool.get(kSingletonSlot) != nullptr) types.push_back(type);
        }
        return types;
    }

    void* addComponentRaw(Entity e, std::type_index type, size_t size, size_t align) {
        if (!isAlive(e)) return nullptr;
        auto it = _pools.find(type);
        if (it == _pools.end()) {
            it = _pools.emplace(type, ComponentPool(size, align)).first;
        }
        return it->second.emplace(e);
    }

    void removeComponentRaw(Entity e, std::type_index type) {
        if (type == std::type_index(typeid(Hierarchy))) unlinkHierarchy(e);
        auto it = _pools.find(type);
        if (it != _pools.end()) it->second.remove(e);
    }

    void* getComponentRaw(Entity e, std::type_index type) {
        auto it = _pools.find(type);
        if (it == _pools.end()) return nullptr;
        return it->second.get(e);
    }

    const void* getComponentRaw(Entity e, std::type_index type) const {
        auto it = _pools.find(type);
        if (it == _pools.end()) return nullptr;
        return it->second.get(e);
    }

private:
    friend class HierarchyManager;

    void unlinkHierarchy(Entity e);
    void releaseEntity(Entity e);
    void removeSingletonRaw(std::type_index type);
    void destroySingletons();

    template <typename T>
    void tryAssignPool(ComponentPool*& slot, bool& ok) {
        auto it = _pools.find(std::type_index(typeid(T)));
        if (it == _pools.end()) {
            ok = false;
            slot = nullptr;
            return;
        }
        slot = &it->second;
    }

    template <typename T>
    ComponentPool& poolFor() {
        auto key = std::type_index(typeid(T));
        auto it = _pools.find(key);
        if (it == _pools.end()) {
            it = _pools.emplace(key, ComponentPool(sizeof(T), alignof(T))).first;
        }
        return it->second;
    }

    static constexpr Entity kSingletonSlot{0, 0};

    uint32_t _nextEntityId = 1;
    size_t _aliveCount = 0;
    uint64_t _revision = 0;
    std::vector<uint32_t> _generations{0};
    std::vector<uint8_t> _alive{0};
    std::vector<uint32_t> _freeIds;
    std::unordered_map<std::type_index, ComponentPool> _pools;
    std::unordered_map<std::type_index, ComponentPool> _singletonPools;
    std::unordered_map<std::type_index, void (*)(void*)> _singletonDestructors;
};

} // namespace gw
