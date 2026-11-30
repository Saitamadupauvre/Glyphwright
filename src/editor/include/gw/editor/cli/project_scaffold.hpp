#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace gw::editor::cli {

struct ScaffoldResult {
    bool ok = false;
    std::filesystem::path projectRoot;
    std::string error;
};

bool is_valid_project_name(std::string_view name);

ScaffoldResult create_project(std::string_view name, const std::filesystem::path& parentPath);

} // namespace gw::editor::cli
