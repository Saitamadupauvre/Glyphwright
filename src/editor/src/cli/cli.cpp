#include "gw/editor/cli/cli.hpp"
#include "clap.hpp"

namespace gw::editor::cli {

namespace {

constexpr const char* kProgramName = "editor";

Command exit_with(int code, std::string out, std::string err = {}) {
    return ExitCommand{code, std::move(out), std::move(err)};
}

std::string top_level_description() {
    return "Glyphwright editor.\n"
           "\n"
           "subcommands:\n"
           "  new <name>    create a default project and exit\n"
           "\n"
           "run 'editor <subcommand> --help' for the arguments of one.";
}

Command parse_new(const std::vector<std::string>& args) {
    clap::App app(std::string(kProgramName) + " new", "create a default project without opening the editor.");
    auto& help = app.flag("-h,--help", "show this help message");
    auto& name = app.positional<std::string>("name", "project name");
    auto& path = app.option<std::string>("-p,--path", "directory to create the project in")
                     .default_value(".");

    bool ok = app.parse(args);
    if (help) return exit_with(0, app.help());
    if (!ok) return exit_with(1, {}, app.error());

    return NewCommand{name.get(), std::filesystem::path(path.get())};
}

Command parse_open(const std::vector<std::string>& args) {
    clap::App app(kProgramName, top_level_description());
    auto& help = app.flag("-h,--help", "show this help message");
    auto& renderer = app.option<std::string>("-r,--renderer", "renderer dynamic library (default: Chafa, or ASCII if unavailable)")
                         .default_value("");
    auto& project = app.positional<std::string>("project", "project directory to open").default_value(".");

    bool ok = app.parse(args);
    if (help) return exit_with(0, app.help());
    if (!ok) return exit_with(1, {}, app.error());

    return OpenCommand{std::filesystem::path(project.get()), std::filesystem::path(renderer.get())};
}

} // namespace

Command parse_command_line(const std::vector<std::string>& args) {
    if (args.size() >= 2 && args[1] == "new") {
        std::vector<std::string> tail(args.begin() + 1, args.end());
        return parse_new(tail);
    }
    return parse_open(args);
}

Command parse_command_line(int argc, char** argv) {
    return parse_command_line(std::vector<std::string>(argv, argv + argc));
}

} // namespace gw::editor::cli
