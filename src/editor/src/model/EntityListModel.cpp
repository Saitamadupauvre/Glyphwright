#include "gw/editor/model/EntityListModel.hpp"
#include <cstdint>
#include <unordered_map>
#include "gw/HierarchyManager.hpp"

namespace gw::editor {

std::vector<EntityListEntry> buildEntityList(const World& world) {
    const std::vector<Entity> entities = HierarchyManager::depthFirstOrder(world);
    std::unordered_map<uint32_t, int> depths;
    depths.reserve(entities.size());

    std::vector<EntityListEntry> result;
    result.reserve(entities.size() + 1);
    result.push_back(EntityListEntry{kInvalidEntity, "World", true});
    for (Entity e : entities) {
        const Entity parent = HierarchyManager::parentOf(world, e);
        const auto parentDepth = world.isAlive(parent) ? depths.find(parent.id) : depths.end();
        const int depth = parentDepth == depths.end() ? 0 : parentDepth->second + 1;
        depths[e.id] = depth;
        const bool hasChildren = !HierarchyManager::childrenOf(world, e).empty();
        result.push_back(EntityListEntry{e, "Entity " + std::to_string(e.id), false, depth, hasChildren});
    }
    return result;
}

} // namespace gw::editor
