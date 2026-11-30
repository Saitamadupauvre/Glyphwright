#pragma once
#include <optional>
#include <ftxui/component/event.hpp>
#include "gw/input/KeyChord.hpp"

namespace gw::editor {

std::optional<KeyChord> key_chord_from_event(const ftxui::Event& event);

} // namespace gw::editor
