#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "gw/World.hpp"
#include "gw/editor/model/EntityListModel.hpp"

namespace gw::editor {

class EntityListCache {
public:
    explicit EntityListCache(const World& world) : _world(world) {}

    const std::vector<EntityListEntry>& entries() const {
        if (!_revision || *_revision != _world.revision()) {
            _entries = buildEntityList(_world);
            _revision = _world.revision();
            ++_rebuildCount;
        }
        return _entries;
    }

    size_t rebuildCount() const { return _rebuildCount; }

private:
    const World& _world;
    mutable std::vector<EntityListEntry> _entries;
    mutable std::optional<uint64_t> _revision;
    mutable size_t _rebuildCount = 0;
};

} // namespace gw::editor
