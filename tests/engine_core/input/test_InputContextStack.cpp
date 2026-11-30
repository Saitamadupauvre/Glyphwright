#include <gtest/gtest.h>
#include "gw/input/InputContextStack.hpp"

namespace {

gw::InputActionMap make_map() {
    gw::InputActionMap map;
    const auto result = map.loadJson(R"({"contexts": {
        "Global": {"App.Quit": ["q"], "Play.Stop": ["s"]},
        "Panel": {"Panel.Search": ["s"]},
        "Modal": {"Edit.Cancel": ["Escape"]}
    }})");
    EXPECT_TRUE(result.ok);
    return map;
}

gw::KeyChord chord(const char* text) { return *gw::parse_key_chord(text); }

} // namespace

TEST(InputContextStack, EmptyStackResolvesNothingAndCannotPop) {
    gw::InputContextStack stack;
    EXPECT_TRUE(stack.empty());
    EXPECT_EQ(stack.top(), nullptr);
    EXPECT_FALSE(stack.pop());
    EXPECT_FALSE(stack.resolve(make_map(), chord("q")));
}

TEST(InputContextStack, TheTopContextWinsAChordConflict) {
    const gw::InputActionMap map = make_map();
    gw::InputContextStack stack;
    stack.push("Global");
    stack.push("Panel");
    ASSERT_TRUE(stack.resolve(map, chord("s")));
    EXPECT_EQ(stack.resolve(map, chord("s"))->action, "Panel.Search");
    EXPECT_EQ(stack.resolve(map, chord("q"))->context, "Global");
}

TEST(InputContextStack, PoppingRestoresTheContextBelow) {
    const gw::InputActionMap map = make_map();
    gw::InputContextStack stack;
    stack.push("Global");
    stack.push("Panel");
    EXPECT_TRUE(stack.pop());
    EXPECT_EQ(stack.top()->name, "Global");
    EXPECT_EQ(stack.resolve(map, chord("s"))->action, "Play.Stop");
}

TEST(InputContextStack, PushOrderDecidesPriority) {
    const gw::InputActionMap map = make_map();
    gw::InputContextStack stack;
    stack.push("Panel");
    stack.push("Global");
    EXPECT_EQ(stack.resolve(map, chord("s"))->action, "Play.Stop");
}

TEST(InputContextStack, ABlockingContextSwallowsEverythingBelow) {
    const gw::InputActionMap map = make_map();
    gw::InputContextStack stack;
    stack.push("Global");
    stack.push("Modal", true);
    EXPECT_FALSE(stack.resolve(map, chord("q")));
    EXPECT_EQ(stack.resolve(map, chord("Escape"))->action, "Edit.Cancel");
    EXPECT_EQ(stack.activeContexts().size(), 1u);
    stack.pop();
    EXPECT_TRUE(stack.resolve(map, chord("q")));
}

TEST(InputContextStack, TheSameContextCanBePushedTwice) {
    gw::InputContextStack stack;
    stack.push("Global");
    stack.push("Global");
    EXPECT_EQ(stack.size(), 2u);
    stack.clear();
    EXPECT_TRUE(stack.empty());
}
