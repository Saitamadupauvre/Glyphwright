#include "gw/editor/model/field_value.hpp"
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <system_error>
#include <type_traits>
#include "gw/Entity.hpp"

namespace gw::editor {

namespace {

std::string_view trimmed(std::string_view text) {
    const size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

template <typename T>
std::vector<std::byte> to_bytes(T value) {
    std::vector<std::byte> bytes(sizeof(T));
    std::memcpy(bytes.data(), &value, sizeof(T));
    return bytes;
}

template <typename T>
std::optional<std::vector<std::byte>> parse_number(std::string_view text) {
    T value{};
    const char* end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || parsed != end) return std::nullopt;
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(value)) return std::nullopt;
    }
    return to_bytes(value);
}

template <typename T>
std::string number_text(const std::byte* address) {
    T value{};
    std::memcpy(&value, address, sizeof(T));
    char buffer[64];
    const std::to_chars_result written = std::to_chars(buffer, buffer + sizeof(buffer), value);
    return std::string(buffer, written.ptr);
}

} // namespace

bool is_editable(FieldType type) { return type != FieldType::Entity; }

std::optional<std::vector<std::byte>> parse_field_value(FieldType type, std::string_view text) {
    const std::string_view value = trimmed(text);
    switch (type) {
        case FieldType::I32: return parse_number<int32_t>(value);
        case FieldType::U32: return parse_number<uint32_t>(value);
        case FieldType::F32: return parse_number<float>(value);
        case FieldType::F64: return parse_number<double>(value);
        case FieldType::Bool:
            if (value == "true") return to_bytes(true);
            if (value == "false") return to_bytes(false);
            return std::nullopt;
        case FieldType::Entity: break;
    }
    return std::nullopt;
}

std::string field_edit_text(FieldType type, const std::byte* address) {
    switch (type) {
        case FieldType::I32: return number_text<int32_t>(address);
        case FieldType::U32: return number_text<uint32_t>(address);
        case FieldType::F32: return number_text<float>(address);
        case FieldType::F64: return number_text<double>(address);
        case FieldType::Bool: {
            bool value = false;
            std::memcpy(&value, address, sizeof(value));
            return value ? "true" : "false";
        }
        case FieldType::Entity: break;
    }
    return {};
}

} // namespace gw::editor
