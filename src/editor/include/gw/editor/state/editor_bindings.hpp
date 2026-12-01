#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include "gw/input/InputActionMap.hpp"

namespace gw::editor {

constexpr std::string_view kEditorBindingsFileName = "editor_input.json";
constexpr std::string_view kGameBindingsFileName = "input.json";

struct BindingsLoadResult {
    InputActionMap map;
    std::vector<std::string> errors;
};

InputActionMap default_editor_bindings();

BindingsLoadResult load_editor_bindings(const std::filesystem::path& projectRoot);

BindingsLoadResult load_game_bindings(const std::filesystem::path& projectRoot);

} // namespace gw::editor
