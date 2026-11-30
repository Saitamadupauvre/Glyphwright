#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace gw {

namespace key {

constexpr uint32_t kSpecialBase = 0x110000;
constexpr uint32_t Up = kSpecialBase + 0;
constexpr uint32_t Down = kSpecialBase + 1;
constexpr uint32_t Left = kSpecialBase + 2;
constexpr uint32_t Right = kSpecialBase + 3;
constexpr uint32_t Enter = kSpecialBase + 4;
constexpr uint32_t Escape = kSpecialBase + 5;
constexpr uint32_t Tab = kSpecialBase + 6;
constexpr uint32_t Backspace = kSpecialBase + 7;
constexpr uint32_t Delete = kSpecialBase + 8;
constexpr uint32_t Home = kSpecialBase + 9;
constexpr uint32_t End = kSpecialBase + 10;
constexpr uint32_t PageUp = kSpecialBase + 11;
constexpr uint32_t PageDown = kSpecialBase + 12;
constexpr uint32_t Space = ' ';

} // namespace key

namespace mod {

constexpr uint8_t None = 0;
constexpr uint8_t Ctrl = 1;
constexpr uint8_t Alt = 2;
constexpr uint8_t Shift = 4;

} // namespace mod

struct KeyChord {
    uint32_t key = 0;
    uint8_t mods = mod::None;

    bool operator==(const KeyChord&) const = default;

    bool isPrintable() const { return key >= ' ' && key < key::kSpecialBase && key != 0x7f && mods == mod::None; }
};

std::optional<KeyChord> parse_key_chord(std::string_view text);

std::string to_string(const KeyChord& chord);

void append_utf8(std::string& out, uint32_t codepoint);

std::optional<uint32_t> decode_utf8_codepoint(std::string_view text);

} // namespace gw
