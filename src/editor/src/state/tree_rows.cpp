#include "gw/editor/state/tree_rows.hpp"

namespace gw::editor {

namespace {

void append_rows(const std::vector<PanelRow>& rows, const std::set<std::string>& toggled, bool expandedByDefault,
                 const std::string& parentId, int depth, std::vector<TreeRow>& out) {
    for (const PanelRow& row : rows) {
        const std::string id = parentId + "/" + row.text;
        const bool hasChildren = !row.children.empty();
        const bool expanded = hasChildren && (toggled.contains(id) != expandedByDefault);
        out.push_back(TreeRow{id, row.text, row.style, depth, hasChildren, expanded, row.target});
        if (expanded) append_rows(row.children, toggled, expandedByDefault, id, depth + 1, out);
    }
}

} // namespace

std::vector<TreeRow> flatten_rows(const std::vector<PanelRow>& rows, const std::set<std::string>& toggled,
                                  bool expandedByDefault) {
    std::vector<TreeRow> out;
    append_rows(rows, toggled, expandedByDefault, "", 0, out);
    return out;
}

} // namespace gw::editor
