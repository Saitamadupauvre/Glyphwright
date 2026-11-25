#pragma once
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

namespace gw::editor::cli {

struct OpenCommand {
    std::filesystem::path projectPath;
    std::filesystem::path rendererLibraryPath;
};

struct NewCommand {
    std::string name;
    std::filesystem::path parentPath;
};

struct ExitCommand {
    int code = 0;
    std::string out;
    std::string err;
};

using Command = std::variant<OpenCommand, NewCommand, ExitCommand>;

Command parse_command_line(const std::vector<std::string>& args);

Command parse_command_line(int argc, char** argv);

} // namespace gw::editor::cli
