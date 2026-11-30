#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include "gw/editor/state/editor_bindings.hpp"

using namespace gw::editor;
namespace fs = std::filesystem;

namespace {

class BindingsFiles : public ::testing::Test {
protected:
    void SetUp() override {
        root = fs::temp_directory_path() /
               (std::string("gw_bindings_") + ::testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::remove_all(root);
        fs::create_directories(root);
    }
    void TearDown() override { fs::remove_all(root); }

    void write(std::string_view name, const char* text) { std::ofstream(root / name) << text; }

    fs::path root;
};

gw::KeyChord chord(const char* text) { return *gw::parse_key_chord(text); }

} // namespace

TEST_F(BindingsFiles, MissingFilesGiveDefaultsAndAnEmptyGameMap) {
    const BindingsLoadResult editor = load_editor_bindings(root);
    EXPECT_TRUE(editor.errors.empty());
    EXPECT_EQ(*editor.map.actionFor("Global", chord("p")), "Play.Start");
    const BindingsLoadResult game = load_game_bindings(root);
    EXPECT_TRUE(game.errors.empty());
    EXPECT_TRUE(game.map.contexts().empty());
}

TEST_F(BindingsFiles, UserFileRebindsAnAction) {
    write(kEditorBindingsFileName, R"({"contexts": {"Global": {"Play.Start": ["r"]}}})");
    const BindingsLoadResult editor = load_editor_bindings(root);
    EXPECT_TRUE(editor.errors.empty());
    EXPECT_EQ(*editor.map.actionFor("Global", chord("r")), "Play.Start");
    EXPECT_EQ(editor.map.actionFor("Global", chord("p")), nullptr);
}

TEST_F(BindingsFiles, InvalidUserFileReportsAndKeepsDefaults) {
    write(kEditorBindingsFileName, "{ nope");
    const BindingsLoadResult editor = load_editor_bindings(root);
    EXPECT_FALSE(editor.errors.empty());
    EXPECT_EQ(*editor.map.actionFor("Global", chord("p")), "Play.Start");
}
