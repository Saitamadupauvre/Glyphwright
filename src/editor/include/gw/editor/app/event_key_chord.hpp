#pragma once
#include <optional>
#include <ftxui/component/event.hpp>
#include "gw/input/KeyChord.hpp"

namespace gw::editor {

std::optional<KeyChord> key_chord_from_event(const ftxui::Event& event);

KeyChord with_shift_state(KeyChord chord, bool shiftHeld);

} // namespace gw::editor
