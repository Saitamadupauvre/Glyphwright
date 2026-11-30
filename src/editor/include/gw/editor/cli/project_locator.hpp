#pragma once
#include <filesystem>
#include <optional>

namespace gw::editor::cli {

inline constexpr const char* kProjectManifestName = "project.json";

std::optional<std::filesystem::path> find_project_root(const std::filesystem::path& start);

} // namespace gw::editor::cli
