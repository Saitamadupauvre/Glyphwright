#pragma once
#include <filesystem>

namespace gw::editor::session {

std::filesystem::path executable_directory();

std::filesystem::path resolve_renderer_path(const std::filesystem::path& requested,
                                            const std::filesystem::path& executableDirectory);

} // namespace gw::editor::session
