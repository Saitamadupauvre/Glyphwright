#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "gw/Entity.hpp"
#include "gw/GameLoop.hpp"
#include "gw/editor/PanelView.hpp"
#include "gw/editor/model/EntityListModel.hpp"

namespace gw::editor {

class EditorHost {
public:
    virtual ~EditorHost() = default;

    virtual const std::vector<EntityListEntry>& entities() = 0;
    virtual std::vector<PanelRow> propertyRows(std::optional<Entity> selected) = 0;
    virtual std::vector<PanelRow> projectRows() = 0;
    virtual size_t consoleLineCount() = 0;
    virtual GameLoop::State playState() = 0;

    virtual void play() = 0;
    virtual void togglePause() = 0;
    virtual void stop() = 0;
    virtual void quit() = 0;
    virtual void pressGameAction(std::string_view action) = 0;
    virtual void commitEdit(const std::string& text) = 0;
};

} // namespace gw::editor
