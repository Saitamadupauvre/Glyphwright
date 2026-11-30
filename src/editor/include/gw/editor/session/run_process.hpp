#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace gw::editor::session {

std::string path_to_utf8(const std::filesystem::path& path);

int run_process(const std::vector<std::string>& command, const std::filesystem::path& logPath);

} // namespace gw::editor::session
