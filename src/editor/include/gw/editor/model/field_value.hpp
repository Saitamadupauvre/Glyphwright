#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "gw/Reflection.hpp"

namespace gw::editor {

bool is_editable(FieldType type);

std::optional<std::vector<std::byte>> parse_field_value(FieldType type, std::string_view text);

std::string field_edit_text(FieldType type, const std::byte* address);

} // namespace gw::editor
