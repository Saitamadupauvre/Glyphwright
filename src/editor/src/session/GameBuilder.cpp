#include "gw/editor/session/GameBuilder.hpp"
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>
#include "gw/editor/session/run_process.hpp"

namespace gw::editor::session {

namespace fs = std::filesystem;

namespace {

constexpr size_t kMaxErrorLines = 8;

bool mentions_error(std::string_view line) {
    constexpr std::string_view needle = "error";
    for (size_t start = 0; start + needle.size() <= line.size(); ++start) {
        size_t i = 0;
        while (i < needle.size() && std::tolower(static_cast<unsigned char>(line[start + i])) == needle[i]) ++i;
        if (i == needle.size()) return true;
    }
    return false;
}

std::string read_log(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::vector<std::string> configure_command(const fs::path& root, const fs::path& buildDir,
                                           const BuildSettings& settings) {
    std::vector<std::string> command{settings.cmakeCommand, "-S",
                                     path_to_utf8(root),    "-B",
                                     path_to_utf8(buildDir), "-G",
                                     settings.generator,    "-DGlyphwright_DIR=" + settings.enginePackageDir};
    if (!settings.generatorPlatform.empty()) command.insert(command.end(), {"-A", settings.generatorPlatform});
    if (!settings.generatorToolset.empty()) command.insert(command.end(), {"-T", settings.generatorToolset});

    const bool visualStudio = settings.generator.rfind("Visual Studio", 0) == 0;
    if (!visualStudio && settings.generator != "Xcode") {
        command.push_back("-DCMAKE_BUILD_TYPE=" + settings.config);
        if (!settings.compiler.empty()) command.push_back("-DCMAKE_CXX_COMPILER=" + settings.compiler);
        if (!settings.makeProgram.empty()) command.push_back("-DCMAKE_MAKE_PROGRAM=" + settings.makeProgram);
    }
    return command;
}

void erase_all(std::string& text, const std::string& part) {
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at)) text.erase(at, part.size());
}

std::string relative_to_project(std::string text, const fs::path& root) {
    erase_all(text, path_to_utf8(root / ""));
    erase_all(text, path_to_utf8((root / "").generic_u8string()));
    return text;
}

BuildResult run_step(const std::vector<std::string>& command, const char* step, const fs::path& root,
                     const fs::path& logPath) {
    BuildResult result;
    result.logPath = logPath;
    const int exitCode = run_process(command, logPath);
    if (exitCode == 0) {
        result.ok = true;
        return result;
    }

    result.error = std::string("game ") + step + " failed";
    if (exitCode < 0) {
        result.error += ": cannot run '" + command.front() + "'";
        return result;
    }
    const std::string summary = relative_to_project(summarize_build_log(read_log(logPath), kMaxErrorLines), root);
    if (!summary.empty()) result.error += "\n" + summary;
    result.error += "\nfull log: " + path_to_utf8(logPath.lexically_relative(root));
    return result;
}

} // namespace

BuildSettings default_build_settings() {
    return BuildSettings{GW_BUILD_CMAKE_COMMAND,
                         GW_BUILD_GENERATOR,
                         GW_BUILD_GENERATOR_PLATFORM,
                         GW_BUILD_GENERATOR_TOOLSET,
                         GW_BUILD_MAKE_PROGRAM,
                         GW_BUILD_CXX_COMPILER,
                         GW_BUILD_CONFIG,
                         GW_ENGINE_PACKAGE_DIR};
}

std::string summarize_build_log(std::string_view log, size_t maxLines) {
    std::vector<std::string_view> all;
    std::vector<std::string_view> errors;
    while (!log.empty()) {
        const size_t end = log.find('\n');
        std::string_view line = log.substr(0, end);
        log = end == std::string_view::npos ? std::string_view{} : log.substr(end + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty()) continue;
        all.push_back(line);
        if (mentions_error(line)) errors.push_back(line);
    }

    const bool hasErrors = !errors.empty();
    const std::vector<std::string_view>& picked = hasErrors ? errors : all;
    const size_t count = picked.size() < maxLines ? picked.size() : maxLines;
    const size_t first = hasErrors ? 0 : picked.size() - count;

    std::string out;
    for (size_t i = first; i < first + count; ++i) {
        if (!out.empty()) out += '\n';
        out += picked[i];
    }
    return out;
}

BuildResult build_game(const fs::path& projectRoot, const BuildSettings& settings) {
    BuildResult result;
    std::error_code ec;
    if (!fs::is_regular_file(projectRoot / "CMakeLists.txt", ec)) {
        result.ok = true;
        return result;
    }

    const fs::path root = fs::absolute(projectRoot, ec);
    const fs::path buildDir = root / "build" / "editor";
    fs::create_directories(buildDir, ec);
    if (ec) {
        result.error = "cannot create '" + path_to_utf8(buildDir) + "': " + ec.message();
        return result;
    }

    const fs::path logPath = buildDir / "gw_build.log";
    fs::remove(logPath, ec);

    result = run_step(configure_command(root, buildDir, settings), "configure", root, logPath);
    if (!result.ok) return result;

    return run_step({settings.cmakeCommand, "--build", path_to_utf8(buildDir), "--config", settings.config}, "build",
                    root, logPath);
}

} // namespace gw::editor::session
