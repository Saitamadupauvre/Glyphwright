#include "gw/editor/cli/project_scaffold.hpp"
#include <fstream>
#include <system_error>
#include "gw/editor/cli/project_locator.hpp"

namespace gw::editor::cli {

namespace {

bool write_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file << content;
    return static_cast<bool>(file);
}

std::string manifest_json(std::string_view name) {
    std::string out = "{\n  \"name\": \"";
    out += name;
    out += "\",\n  \"engineVersion\": \"0.1.0\",\n  \"defaultScene\": \"scenes/main.scene.json\"\n}\n";
    return out;
}

std::string cmake_quoted(std::string_view value) {
    std::string out = "\"";
    for (char c : value) {
        if (c == '\\') {
            out += '/';
            continue;
        }
        if (c == '"' || c == '$') out += '\\';
        out += c;
    }
    out += '"';
    return out;
}

std::string cmake_file(std::string_view name, std::string_view enginePackageDir) {
    std::string out = "cmake_minimum_required(VERSION 3.27)\nproject(";
    out += name;
    out += " CXX)\n\nfind_package(Glyphwright REQUIRED CONFIG";
    if (!enginePackageDir.empty()) out += " HINTS " + cmake_quoted(enginePackageDir);
    out += ")\n\nengine_add_game(";
    out += name;
    out += ")\n";
    return out;
}

} // namespace

bool is_valid_project_name(std::string_view name) {
    if (name.empty() || name == "." || name == "..") return false;
    for (char c : name) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                  c == '-';
        if (!ok) return false;
    }
    return true;
}

std::string_view default_engine_package_dir() { return GW_ENGINE_PACKAGE_DIR; }

ScaffoldResult create_project(std::string_view name, const std::filesystem::path& parentPath,
                              std::string_view enginePackageDir) {
    ScaffoldResult result;

    if (!is_valid_project_name(name)) {
        result.error = "invalid project name '" + std::string(name) +
                       "': use letters, digits, '_' and '-' only";
        return result;
    }

    std::error_code ec;
    std::filesystem::path root = parentPath / std::string(name);

    if (std::filesystem::exists(root, ec)) {
        bool isEmptyDir = std::filesystem::is_directory(root, ec) && std::filesystem::is_empty(root, ec);
        if (!isEmptyDir) {
            result.error = "'" + root.string() + "' already exists and is not an empty directory";
            return result;
        }
    }

    for (const char* sub : {"scenes", "assets", "src/components", "src/systems"}) {
        std::filesystem::create_directories(root / sub, ec);
        if (ec) {
            result.error = "cannot create '" + (root / sub).string() + "': " + ec.message();
            return result;
        }
    }

    struct FileSpec {
        std::filesystem::path path;
        std::string content;
    };
    const FileSpec files[] = {
        {root / kProjectManifestName, manifest_json(name)},
        {root / "CMakeLists.txt", cmake_file(name, enginePackageDir)},
        {root / "scenes" / "main.scene.json", "{\"entities\":[],\"singletons\":{}}\n"},
        {root / "src" / "game_module.cpp", ""},
    };
    for (const auto& f : files) {
        if (!write_file(f.path, f.content)) {
            result.error = "cannot write '" + f.path.string() + "'";
            return result;
        }
    }

    result.ok = true;
    result.projectRoot = root;
    return result;
}

} // namespace gw::editor::cli
