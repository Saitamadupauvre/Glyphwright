#pragma once
#include <cstddef>
#include <vector>
#include "gw/Entity.hpp"
#include "gw/World.hpp"
#include "gw/editor/PanelView.hpp"
#include "gw/editor/model/EntityListCache.hpp"

namespace gw::editor {

class EntityListPanel {
public:
    explicit EntityListPanel(const World& world);

    PanelView view() const;
    const std::vector<EntityListEntry>& entries() const;
    Entity entityAt(std::size_t index) const;
    std::size_t entityCount() const;

private:
    EntityListCache _cache;
};

} // namespace gw::editor
