#pragma once
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "gw/editor/PanelView.hpp"

namespace gw::editor {

struct TreeRow {
    std::string id;
    std::string text;
    RowStyle style = RowStyle::Normal;
    int depth = 0;
    bool hasChildren = false;
    bool expanded = false;
    std::optional<RowTarget> target = std::nullopt;
};

std::vector<TreeRow> flatten_rows(const std::vector<PanelRow>& rows, const std::set<std::string>& toggled,
                                  bool expandedByDefault);

} // namespace gw::editor
