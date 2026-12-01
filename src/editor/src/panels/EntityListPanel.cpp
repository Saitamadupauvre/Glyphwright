#include "gw/editor/panels/EntityListPanel.hpp"

namespace gw::editor {

EntityListPanel::EntityListPanel(const World& world) : _cache(world) {}

PanelView EntityListPanel::view() const {
    PanelView view;
    view.title = "Entities";
    for (const auto& entry : _cache.entries()) {
        view.rows.push_back(PanelRow{entry.label, RowStyle::Normal, entry.depth, {}});
    }
    return view;
}

const std::vector<EntityListEntry>& EntityListPanel::entries() const { return _cache.entries(); }

Entity EntityListPanel::entityAt(std::size_t index) const { return _cache.entries().at(index).entity; }

std::size_t EntityListPanel::entityCount() const { return _cache.entries().size(); }

} // namespace gw::editor
