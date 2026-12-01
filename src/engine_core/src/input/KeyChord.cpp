#include "gw/input/KeyChord.hpp"
#include <array>

namespace gw {

namespace {

struct NamedKey {
    std::string_view name;
    uint32_t key;
};

constexpr std::array<NamedKey, 14> kNamedKeys{{
    {"Up", key::Up},
    {"Down", key::Down},
    {"Left", key::Left},
    {"Right", key::Right},
    {"Enter", key::Enter},
    {"Escape", key::Escape},
    {"Tab", key::Tab},
    {"Backspace", key::Backspace},
    {"Delete", key::Delete},
    {"Home", key::Home},
    {"End", key::End},
    {"PageUp", key::PageUp},
    {"PageDown", key::PageDown},
    {"Space", key::Space},
}};

struct NamedMod {
    std::string_view prefix;
    uint8_t bit;
};

constexpr std::array<NamedMod, 3> kNamedMods{{
    {"Ctrl+", mod::Ctrl},
    {"Alt+", mod::Alt},
    {"Shift+", mod::Shift},
}};

} // namespace

std::optional<uint32_t> decode_utf8_codepoint(std::string_view text) {
    if (text.empty()) return std::nullopt;
    const auto lead = static_cast<unsigned char>(text[0]);
    size_t length = 0;
    uint32_t value = 0;
    if (lead < 0x80) {
        length = 1;
        value = lead;
    } else if ((lead & 0xE0) == 0xC0) {
        length = 2;
        value = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        length = 3;
        value = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        length = 4;
        value = lead & 0x07;
    } else {
        return std::nullopt;
    }
    if (text.size() != length) return std::nullopt;
    for (size_t i = 1; i < length; ++i) {
        const auto next = static_cast<unsigned char>(text[i]);
        if ((next & 0xC0) != 0x80) return std::nullopt;
        value = (value << 6) | (next & 0x3F);
    }
    return value;
}

void append_utf8(std::string& out, uint32_t value) {
    if (value < 0x80) {
        out += static_cast<char>(value);
    } else if (value < 0x800) {
        out += static_cast<char>(0xC0 | (value >> 6));
        out += static_cast<char>(0x80 | (value & 0x3F));
    } else if (value < 0x10000) {
        out += static_cast<char>(0xE0 | (value >> 12));
        out += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (value & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (value >> 18));
        out += static_cast<char>(0x80 | ((value >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (value & 0x3F));
    }
}

std::optional<KeyChord> parse_key_chord(std::string_view text) {
    KeyChord chord;
    bool consumed = true;
    while (consumed) {
        consumed = false;
        for (const NamedMod& named : kNamedMods) {
            if (text.size() > named.prefix.size() && text.substr(0, named.prefix.size()) == named.prefix) {
                if ((chord.mods & named.bit) != 0) return std::nullopt;
                chord.mods |= named.bit;
                text.remove_prefix(named.prefix.size());
                consumed = true;
            }
        }
    }

    bool isNamed = false;
    for (const NamedKey& named : kNamedKeys) {
        if (named.name == text) {
            chord.key = named.key;
            isNamed = true;
        }
    }
    if (!isNamed) {
        const std::optional<uint32_t> codepoint = decode_utf8_codepoint(text);
        if (!codepoint || *codepoint <= ' ' || *codepoint == 0x7f) return std::nullopt;
        chord.key = *codepoint;
    }

    const bool isCharacter = chord.key < key::kSpecialBase;
    if (isCharacter && (chord.mods & mod::Shift) != 0 && (chord.mods & mod::Ctrl) == 0) return std::nullopt;
    if (isCharacter && (chord.mods & mod::Ctrl) != 0 && chord.key >= 'A' && chord.key <= 'Z') {
        chord.key += 'a' - 'A';
    }
    return chord;
}

std::string to_string(const KeyChord& chord) {
    std::string out;
    for (const NamedMod& named : kNamedMods) {
        if ((chord.mods & named.bit) != 0) out += named.prefix;
    }
    for (const NamedKey& named : kNamedKeys) {
        if (named.key == chord.key) {
            out += named.name;
            return out;
        }
    }
    uint32_t value = chord.key;
    if ((chord.mods & mod::Ctrl) != 0 && value >= 'a' && value <= 'z') value -= 'a' - 'A';
    append_utf8(out, value);
    return out;
}

} // namespace gw
