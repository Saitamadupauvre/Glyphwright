#include "gw/editor/cli/project_locator.hpp"
#include <system_error>

namespace gw::editor::cli {

std::optional<std::filesystem::path> find_project_root(const std::filesystem::path& start) {
    std::error_code ec;
    std::filesystem::path current = std::filesystem::absolute(start, ec);
    if (ec) return std::nullopt;
    current = current.lexically_normal();
    if (!current.has_filename() && current.has_parent_path()) current = current.parent_path();

    while (true) {
        if (std::filesystem::is_regular_file(current / kProjectManifestName, ec)) return current;
        std::filesystem::path parent = current.parent_path();
        if (parent == current) return std::nullopt;
        current = parent;
    }
}

} // namespace gw::editor::cli
