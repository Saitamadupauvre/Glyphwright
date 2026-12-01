#include <gtest/gtest.h>
#include "gw/input/InputActionMap.hpp"

namespace {

gw::KeyChord chord(const char* text) { return *gw::parse_key_chord(text); }

constexpr const char* kBase = R"({"contexts": {
    "Global": {"App.Quit": ["q"], "Play.Stop": ["s"]},
    "List": {"List.Down": ["Down", "j"]}
}})";

} // namespace

TEST(InputActionMap, LoadsBindingsAndResolvesThem) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    ASSERT_NE(map.actionFor("List", chord("j")), nullptr);
    EXPECT_EQ(*map.actionFor("List", chord("j")), "List.Down");
    EXPECT_EQ(*map.actionFor("List", chord("Down")), "List.Down");
}

TEST(InputActionMap, UnboundChordActionAndContextResolveToNothing) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    EXPECT_EQ(map.actionFor("List", chord("x")), nullptr);
    EXPECT_EQ(map.actionFor("Nope", chord("j")), nullptr);
    EXPECT_EQ(map.chordsFor("List", "List.Up"), nullptr);
}

TEST(InputActionMap, AnActionMayHaveNoChord) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(R"({"contexts": {"A": {"A.None": []}}})").ok);
    ASSERT_NE(map.chordsFor("A", "A.None"), nullptr);
    EXPECT_TRUE(map.chordsFor("A", "A.None")->empty());
}

TEST(InputActionMap, EmptyContextsObjectIsValid) {
    gw::InputActionMap map;
    EXPECT_TRUE(map.loadJson(R"({"contexts": {}})").ok);
    EXPECT_TRUE(map.contexts().empty());
}

TEST(InputActionMap, DuplicateChordInOneContextIsAnError) {
    gw::InputActionMap map;
    const gw::InputMapResult result = map.loadJson(R"({"contexts": {"A": {"One": ["x"], "Two": ["x"]}}})");
    ASSERT_FALSE(result.ok);
    EXPECT_NE(result.errors.front().find("bound twice"), std::string::npos);
}

TEST(InputActionMap, SameChordRepeatedOnOneActionIsAnError) {
    gw::InputActionMap map;
    EXPECT_FALSE(map.loadJson(R"({"contexts": {"A": {"One": ["x", "x"]}}})").ok);
}

TEST(InputActionMap, SameChordInDifferentContextsIsAllowed) {
    gw::InputActionMap map;
    EXPECT_TRUE(map.loadJson(R"({"contexts": {"A": {"One": ["x"]}, "B": {"Two": ["x"]}}})").ok);
}

TEST(InputActionMap, InvalidInputIsRejectedAndLeavesTheMapUntouched) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    for (const char* json : {"", "{", "[]", "{}", R"({"contexts": []})", R"({"contexts": {"A": 1}})",
                             R"({"contexts": {"A": {"One": "x"}}})", R"({"contexts": {"A": {"One": [1]}}})",
                             R"({"contexts": {"A": {"One": ["Nope"]}}})",
                             R"({"contexts": {"A": {"One": ["x"], "One": ["y"]}}})",
                             R"({"contexts": {"A": {}, "A": {}}})"}) {
        const gw::InputMapResult result = map.loadJson(json);
        EXPECT_FALSE(result.ok) << json;
        EXPECT_FALSE(result.errors.empty()) << json;
        EXPECT_NE(map.actionFor("List", chord("j")), nullptr) << json;
    }
}

TEST(InputActionMap, OverridesReplaceOneActionAndKeepTheOthers) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    ASSERT_TRUE(map.applyOverridesJson(R"({"contexts": {"List": {"List.Down": ["n"]}}})").ok);
    EXPECT_EQ(map.actionFor("List", chord("j")), nullptr);
    EXPECT_EQ(*map.actionFor("List", chord("n")), "List.Down");
    EXPECT_EQ(*map.actionFor("Global", chord("q")), "App.Quit");
}

TEST(InputActionMap, ConflictingOverrideIsRejectedAsAWhole) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    EXPECT_FALSE(map.applyOverridesJson(R"({"contexts": {"Global": {"App.Quit": ["s"]}}})").ok);
    EXPECT_EQ(*map.actionFor("Global", chord("q")), "App.Quit");
    EXPECT_EQ(*map.actionFor("Global", chord("s")), "Play.Stop");
}

TEST(InputActionMap, OverrideMaySwapTwoBindings) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    ASSERT_TRUE(map.applyOverridesJson(R"({"contexts": {"Global": {"App.Quit": ["s"], "Play.Stop": ["q"]}}})").ok);
    EXPECT_EQ(*map.actionFor("Global", chord("s")), "App.Quit");
}

TEST(InputActionMap, BindRefusesAConflict) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    EXPECT_FALSE(map.bind("Global", "App.Quit", {chord("s")}).ok);
    EXPECT_TRUE(map.bind("Global", "App.Quit", {chord("x")}).ok);
    EXPECT_EQ(*map.actionFor("Global", chord("x")), "App.Quit");
}

TEST(InputActionMap, SaveThenLoadKeepsTheBindings) {
    gw::InputActionMap map;
    ASSERT_TRUE(map.loadJson(kBase).ok);
    ASSERT_TRUE(map.bind("List", "List.Quote", {chord("\""), chord("\\")}).ok);

    gw::InputActionMap reloaded;
    ASSERT_TRUE(reloaded.loadJson(map.toJson()).ok) << map.toJson();
    EXPECT_EQ(reloaded.toJson(), map.toJson());
    EXPECT_EQ(*reloaded.actionFor("List", chord("\\")), "List.Quote");
}
