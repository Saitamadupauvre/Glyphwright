#include <gtest/gtest.h>
#include "gw/editor/app/event_key_chord.hpp"

using gw::editor::key_chord_from_event;

namespace {

void expect_chord(const ftxui::Event& event, const char* text) {
    const auto chord = key_chord_from_event(event);
    ASSERT_TRUE(chord) << text;
    EXPECT_EQ(gw::to_string(*chord), text);
}

} // namespace

TEST(EventKeyChord, MapsCharactersSpecialKeysAndControlCodes) {
    expect_chord(ftxui::Event::Character('z'), "z");
    expect_chord(ftxui::Event::Character(':'), ":");
    expect_chord(ftxui::Event::Character(' '), "Space");
    expect_chord(ftxui::Event::Return, "Enter");
    expect_chord(ftxui::Event::Escape, "Escape");
    expect_chord(ftxui::Event::Tab, "Tab");
    expect_chord(ftxui::Event::TabReverse, "Shift+Tab");
    expect_chord(ftxui::Event::Backspace, "Backspace");
    expect_chord(ftxui::Event::ArrowUp, "Up");
    expect_chord(ftxui::Event::CtrlP, "Ctrl+P");
    expect_chord(ftxui::Event::CtrlC, "Ctrl+C");
}

TEST(EventKeyChord, NonKeyEventsAreIgnored) {
    EXPECT_FALSE(key_chord_from_event(ftxui::Event::Custom));
    EXPECT_FALSE(key_chord_from_event(ftxui::Event::Mouse("", ftxui::Mouse{})));
}
