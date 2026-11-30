#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace gw::editor::session {

struct BuildSettings {
    std::string cmakeCommand;
    std::string generator;
    std::string generatorPlatform;
    std::string generatorToolset;
    std::string makeProgram;
    std::string compiler;
    std::string config;
    std::string enginePackageDir;
};

struct BuildResult {
    bool ok = false;
    std::string error;
    std::filesystem::path logPath;
};

BuildSettings default_build_settings();

std::string summarize_build_log(std::string_view log, size_t maxLines);

BuildResult build_game(const std::filesystem::path& projectRoot, const BuildSettings& settings);

} // namespace gw::editor::session
