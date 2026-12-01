#include "gw/editor/app/event_key_chord.hpp"
#include <utility>

namespace gw::editor {

std::optional<KeyChord> key_chord_from_event(const ftxui::Event& event) {
    const std::pair<const ftxui::Event*, KeyChord> special[] = {
        {&ftxui::Event::Return, {key::Enter, mod::None}},
        {&ftxui::Event::Escape, {key::Escape, mod::None}},
        {&ftxui::Event::Tab, {key::Tab, mod::None}},
        {&ftxui::Event::TabReverse, {key::Tab, mod::Shift}},
        {&ftxui::Event::Backspace, {key::Backspace, mod::None}},
        {&ftxui::Event::Delete, {key::Delete, mod::None}},
        {&ftxui::Event::ArrowUp, {key::Up, mod::None}},
        {&ftxui::Event::ArrowDown, {key::Down, mod::None}},
        {&ftxui::Event::ArrowLeft, {key::Left, mod::None}},
        {&ftxui::Event::ArrowRight, {key::Right, mod::None}},
        {&ftxui::Event::ArrowUpCtrl, {key::Up, mod::Ctrl}},
        {&ftxui::Event::ArrowDownCtrl, {key::Down, mod::Ctrl}},
        {&ftxui::Event::ArrowLeftCtrl, {key::Left, mod::Ctrl}},
        {&ftxui::Event::ArrowRightCtrl, {key::Right, mod::Ctrl}},
        {&ftxui::Event::Home, {key::Home, mod::None}},
        {&ftxui::Event::End, {key::End, mod::None}},
        {&ftxui::Event::PageUp, {key::PageUp, mod::None}},
        {&ftxui::Event::PageDown, {key::PageDown, mod::None}},
    };
    for (const auto& [candidate, chord] : special) {
        if (event == *candidate) return chord;
    }

    if (event.is_character()) {
        const std::optional<uint32_t> codepoint = decode_utf8_codepoint(event.character());
        if (!codepoint || *codepoint < ' ' || *codepoint == 0x7f) return std::nullopt;
        return KeyChord{*codepoint, mod::None};
    }

    const std::string& input = event.input();
    if (input.size() == 1 && input[0] >= 1 && input[0] <= 26) {
        return KeyChord{static_cast<uint32_t>('a' + input[0] - 1), mod::Ctrl};
    }
    return std::nullopt;
}

KeyChord with_shift_state(KeyChord chord, bool shiftHeld) {
    const bool controlLetter = chord.mods == mod::Ctrl && chord.key >= 'a' && chord.key <= 'z';
    if (controlLetter && shiftHeld) chord.mods |= mod::Shift;
    return chord;
}

} // namespace gw::editor
