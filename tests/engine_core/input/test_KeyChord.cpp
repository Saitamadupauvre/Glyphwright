#include <gtest/gtest.h>
#include "gw/input/KeyChord.hpp"

TEST(KeyChord, ParsesPrintableCharactersCaseSensitively) {
    ASSERT_TRUE(gw::parse_key_chord("h"));
    ASSERT_TRUE(gw::parse_key_chord("H"));
    EXPECT_NE(*gw::parse_key_chord("h"), *gw::parse_key_chord("H"));
}

TEST(KeyChord, ParsesNamedKeysAndModifiers) {
    EXPECT_EQ(*gw::parse_key_chord("Enter"), (gw::KeyChord{gw::key::Enter, gw::mod::None}));
    EXPECT_EQ(*gw::parse_key_chord("Shift+Tab"), (gw::KeyChord{gw::key::Tab, gw::mod::Shift}));
    EXPECT_EQ(*gw::parse_key_chord("Ctrl+P"), (gw::KeyChord{'p', gw::mod::Ctrl}));
    EXPECT_EQ(*gw::parse_key_chord("Ctrl+p"), *gw::parse_key_chord("Ctrl+P"));
}

TEST(KeyChord, PlusIsAKeyOfItsOwn) {
    EXPECT_EQ(*gw::parse_key_chord("+"), (gw::KeyChord{'+', gw::mod::None}));
    EXPECT_EQ(*gw::parse_key_chord("Ctrl++"), (gw::KeyChord{'+', gw::mod::Ctrl}));
}

TEST(KeyChord, ParsesMultiByteCharacters) {
    const auto chord = gw::parse_key_chord("\xc3\xa9");
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->key, 0xE9u);
    EXPECT_EQ(gw::to_string(*chord), "\xc3\xa9");
}

TEST(KeyChord, RejectsInvalidText) {
    for (const char* text : {"", "ab", "Ctrl+", "Ctrl+Ctrl+a", "Shift+h", "Meta+a", " ", "enter", "\xc3"}) {
        EXPECT_FALSE(gw::parse_key_chord(text)) << text;
    }
}

TEST(KeyChord, RoundTripsThroughText) {
    for (const char* text : {"j", "G", ":", "+", "-", "Up", "Space", "Escape", "Shift+Tab", "Ctrl+P", "Alt+x"}) {
        const auto chord = gw::parse_key_chord(text);
        ASSERT_TRUE(chord) << text;
        EXPECT_EQ(gw::to_string(*chord), text);
    }
}

TEST(KeyChord, ShiftOnACharacterNeedsCtrl) {
    const auto chord = gw::parse_key_chord("Ctrl+Shift+Z");
    ASSERT_TRUE(chord.has_value());
    EXPECT_EQ(*chord, (gw::KeyChord{'z', gw::mod::Ctrl | gw::mod::Shift}));
    EXPECT_EQ(gw::to_string(*chord), "Ctrl+Shift+Z");
    EXPECT_NE(*chord, *gw::parse_key_chord("Ctrl+Z"));
    EXPECT_FALSE(gw::parse_key_chord("Shift+z").has_value());
    EXPECT_FALSE(gw::parse_key_chord("Alt+Shift+z").has_value());
}
