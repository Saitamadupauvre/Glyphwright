#include "gw/editor/state/editor_bindings.hpp"
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace gw::editor {

namespace {

constexpr const char* kDefaultBindings = R"json({"contexts": {
    "Global": {
        "Focus.Next": ["Tab"],
        "Focus.Prev": ["Shift+Tab"],
        "Focus.Left": ["H", "Ctrl+Left"],
        "Focus.Down": ["J", "Ctrl+Down"],
        "Focus.Up": ["K", "Ctrl+Up"],
        "Focus.Right": ["L", "Ctrl+Right"],
        "Focus.Entities": ["1"],
        "Focus.Game": ["2"],
        "Focus.Properties": ["3"],
        "Focus.Bottom": ["4"],
        "Play.Start": ["p"],
        "Play.Pause": ["o"],
        "Play.Stop": ["s"],
        "History.Undo": ["u", "Ctrl+Z"],
        "History.Redo": ["U", "Ctrl+Shift+Z", "Ctrl+R"],
        "Scene.Save": ["w", "Ctrl+S"],
        "Panel.Shrink": ["-"],
        "Panel.Grow": ["+", "="],
        "Palette.Open": [":", "Ctrl+P"],
        "App.Quit": ["q", "Ctrl+C"]
    },
    "Entities": {
        "Entity.Create": ["a"],
        "Entity.CreateChild": ["A"],
        "Entity.Reparent": ["m"],
        "Entity.MoveUp": ["["],
        "Entity.MoveDown": ["]"],
        "Entity.Delete": ["d", "Delete"],
        "List.Up": ["Up", "k"],
        "List.Down": ["Down", "j"],
        "List.Collapse": ["Left", "h"],
        "List.Expand": ["Right", "l"],
        "List.Top": ["g", "Home"],
        "List.Bottom": ["G", "End"]
    },
    "Properties": {
        "Field.Edit": ["Enter"],
        "Component.Add": ["a"],
        "Component.Remove": ["d", "Delete"],
        "List.Up": ["Up", "k"],
        "List.Down": ["Down", "j"],
        "List.Collapse": ["Left", "h"],
        "List.Expand": ["Right", "l"],
        "List.Top": ["g", "Home"],
        "List.Bottom": ["G", "End"]
    },
    "Console": {
        "List.Up": ["Up", "k"],
        "List.Down": ["Down", "j"],
        "List.Top": ["g", "Home"],
        "List.Bottom": ["G", "End"],
        "Tabs.Prev": ["[", "Left", "h"],
        "Tabs.Next": ["t", "]", "Right", "l"]
    },
    "Project": {
        "List.Up": ["Up", "k"],
        "List.Down": ["Down", "j"],
        "List.Collapse": ["Left", "h"],
        "List.Expand": ["Right", "l"],
        "List.Top": ["g", "Home"],
        "List.Bottom": ["G", "End"],
        "Tabs.Prev": ["["],
        "Tabs.Next": ["t", "]"]
    },
    "GameCapture": {
        "Game.CommandKey": ["Enter"]
    },
    "Palette": {
        "Palette.Up": ["Up"],
        "Palette.Down": ["Down"],
        "Palette.Confirm": ["Enter"],
        "Palette.Cancel": ["Escape"]
    },
    "Editing": {
        "Edit.Confirm": ["Enter"],
        "Edit.Cancel": ["Escape"]
    },
    "ConfirmQuit": {
        "Quit.Confirm": ["y", "Enter"],
        "Quit.Cancel": ["n", "Escape"]
    }
}})json";

std::optional<std::string> read_optional_file(const std::filesystem::path& path, BindingsLoadResult& result) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return std::nullopt;
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        result.errors.push_back("cannot read '" + path.string() + "'");
        return std::nullopt;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

void collect_errors(const std::filesystem::path& path, const InputMapResult& applied, BindingsLoadResult& result) {
    for (const std::string& error : applied.errors) {
        result.errors.push_back(path.filename().string() + ": " + error);
    }
}

} // namespace

InputActionMap default_editor_bindings() {
    InputActionMap map;
    const InputMapResult loaded = map.loadJson(kDefaultBindings);
    if (!loaded.ok) throw std::logic_error("invalid default editor bindings: " + loaded.errors.front());
    return map;
}

BindingsLoadResult load_editor_bindings(const std::filesystem::path& projectRoot) {
    BindingsLoadResult result;
    result.map = default_editor_bindings();
    const std::filesystem::path path = projectRoot / kEditorBindingsFileName;
    if (const std::optional<std::string> text = read_optional_file(path, result)) {
        collect_errors(path, result.map.applyOverridesJson(*text), result);
    }
    return result;
}

BindingsLoadResult load_game_bindings(const std::filesystem::path& projectRoot) {
    BindingsLoadResult result;
    const std::filesystem::path path = projectRoot / kGameBindingsFileName;
    if (const std::optional<std::string> text = read_optional_file(path, result)) {
        collect_errors(path, result.map.loadJson(*text), result);
    }
    return result;
}

} // namespace gw::editor
