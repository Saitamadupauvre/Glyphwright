#pragma once
#include <optional>
#include <string>
#include <vector>

namespace gw::editor {

enum class RowStyle { Normal, Bold, Dim };

struct RowTarget {
    std::string component;
    std::string field;

    bool operator==(const RowTarget&) const = default;
};

struct PanelRow {
    std::string text;
    RowStyle style = RowStyle::Normal;
    int depth = 0;
    std::vector<PanelRow> children;
    std::optional<RowTarget> target = std::nullopt;
};

struct PanelView {
    std::string title;
    std::vector<PanelRow> rows;
};

} // namespace gw::editor
