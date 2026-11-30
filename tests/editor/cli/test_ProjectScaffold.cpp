#include <gtest/gtest.h>
#include <atomic>
#include <fstream>
#include <sstream>
#include "gw/editor/cli/project_locator.hpp"
#include "gw/editor/cli/project_scaffold.hpp"

using namespace gw::editor::cli;
namespace fs = std::filesystem;

namespace {

class ScaffoldTest : public ::testing::Test {
protected:
    void SetUp() override {
        static std::atomic<int> counter{0};
        _dir = fs::temp_directory_path() / ("gw_scaffold_" + std::to_string(counter++) + "_" +
                                            std::to_string(reinterpret_cast<uintptr_t>(this)));
        fs::remove_all(_dir);
        fs::create_directories(_dir);
    }
    void TearDown() override { fs::remove_all(_dir); }

    std::string read(const fs::path& p) {
        std::ifstream f(p, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    fs::path _dir;
};

} // namespace

TEST(ProjectName, AcceptsSimpleNames) {
    EXPECT_TRUE(is_valid_project_name("demo"));
    EXPECT_TRUE(is_valid_project_name("My_Game-2"));
    EXPECT_TRUE(is_valid_project_name("a"));
}

TEST(ProjectName, RejectsEmptyDotsSeparatorsAndSpaces) {
    EXPECT_FALSE(is_valid_project_name(""));
    EXPECT_FALSE(is_valid_project_name("."));
    EXPECT_FALSE(is_valid_project_name(".."));
    EXPECT_FALSE(is_valid_project_name("a/b"));
    EXPECT_FALSE(is_valid_project_name("a\\b"));
    EXPECT_FALSE(is_valid_project_name("../x"));
    EXPECT_FALSE(is_valid_project_name("my game"));
    EXPECT_FALSE(is_valid_project_name("quo\"te"));
}

TEST_F(ScaffoldTest, CreatesDefaultLayout) {
    ScaffoldResult r = create_project("demo", _dir);
    ASSERT_TRUE(r.ok) << r.error;
    EXPECT_EQ(r.projectRoot, _dir / "demo");
    EXPECT_TRUE(fs::is_regular_file(r.projectRoot / "project.json"));
    EXPECT_TRUE(fs::is_regular_file(r.projectRoot / "CMakeLists.txt"));
    EXPECT_TRUE(fs::is_regular_file(r.projectRoot / "scenes" / "main.scene.json"));
    EXPECT_TRUE(fs::is_regular_file(r.projectRoot / "src" / "game_module.cpp"));
    EXPECT_TRUE(fs::is_directory(r.projectRoot / "assets"));
    EXPECT_TRUE(fs::is_directory(r.projectRoot / "src" / "components"));
    EXPECT_TRUE(fs::is_directory(r.projectRoot / "src" / "systems"));
}

TEST_F(ScaffoldTest, ManifestAndCmakeCarryProjectName) {
    ScaffoldResult r = create_project("demo", _dir);
    ASSERT_TRUE(r.ok);
    EXPECT_NE(read(r.projectRoot / "project.json").find("\"name\": \"demo\""), std::string::npos);
    EXPECT_NE(read(r.projectRoot / "CMakeLists.txt").find("engine_add_game(demo)"), std::string::npos);
}

TEST_F(ScaffoldTest, CmakeFindsTheEnginePackageBeforeAddingTheGame) {
    ScaffoldResult r = create_project("demo", _dir, "/opt/glyphwright/build");
    ASSERT_TRUE(r.ok) << r.error;
    const std::string cmake = read(r.projectRoot / "CMakeLists.txt");
    const size_t find = cmake.find("find_package(Glyphwright REQUIRED CONFIG HINTS \"/opt/glyphwright/build\")");
    ASSERT_NE(find, std::string::npos) << cmake;
    EXPECT_LT(find, cmake.find("engine_add_game(demo)"));
}

TEST_F(ScaffoldTest, EnginePackageHintIsEscapedForCmake) {
    ScaffoldResult r = create_project("demo", _dir, "C:\\My Engine\\$ENV{X}\\a\"b");
    ASSERT_TRUE(r.ok) << r.error;
    const std::string cmake = read(r.projectRoot / "CMakeLists.txt");
    EXPECT_NE(cmake.find("HINTS \"C:/My Engine/\\$ENV{X}/a\\\"b\")"), std::string::npos) << cmake;
}

TEST_F(ScaffoldTest, EmptyEnginePackageDirOmitsTheHint) {
    ScaffoldResult r = create_project("demo", _dir, "");
    ASSERT_TRUE(r.ok) << r.error;
    const std::string cmake = read(r.projectRoot / "CMakeLists.txt");
    EXPECT_NE(cmake.find("find_package(Glyphwright REQUIRED CONFIG)"), std::string::npos) << cmake;
    EXPECT_EQ(cmake.find("HINTS"), std::string::npos);
}

TEST(EnginePackageDir, DefaultPointsAtTheExportedBuildTreePackage) {
    const fs::path dir(default_engine_package_dir());
    EXPECT_TRUE(fs::is_regular_file(dir / "GlyphwrightConfig.cmake"));
    EXPECT_TRUE(fs::is_regular_file(dir / "GlyphwrightTargets.cmake"));
}

TEST_F(ScaffoldTest, CreatesMissingParentDirectories) {
    ScaffoldResult r = create_project("demo", _dir / "a" / "b");
    ASSERT_TRUE(r.ok) << r.error;
    EXPECT_TRUE(fs::is_regular_file(_dir / "a" / "b" / "demo" / "project.json"));
}

TEST_F(ScaffoldTest, RefusesNonEmptyExistingDirectoryAndKeepsContent) {
    fs::create_directories(_dir / "demo");
    std::ofstream(_dir / "demo" / "keep.txt") << "keep";

    ScaffoldResult r = create_project("demo", _dir);
    EXPECT_FALSE(r.ok);
    EXPECT_FALSE(r.error.empty());
    EXPECT_EQ(read(_dir / "demo" / "keep.txt"), "keep");
    EXPECT_FALSE(fs::exists(_dir / "demo" / "project.json"));
}

TEST_F(ScaffoldTest, AcceptsExistingEmptyDirectory) {
    fs::create_directories(_dir / "demo");
    ScaffoldResult r = create_project("demo", _dir);
    EXPECT_TRUE(r.ok) << r.error;
}

TEST_F(ScaffoldTest, SecondCreateFails) {
    ASSERT_TRUE(create_project("demo", _dir).ok);
    ScaffoldResult second = create_project("demo", _dir);
    EXPECT_FALSE(second.ok);
}

TEST_F(ScaffoldTest, InvalidNameWritesNothing) {
    ScaffoldResult r = create_project("../evil", _dir);
    EXPECT_FALSE(r.ok);
    EXPECT_TRUE(fs::is_empty(_dir));
}

TEST_F(ScaffoldTest, ParentPathThatIsAFileFails) {
    std::ofstream(_dir / "file") << "x";
    ScaffoldResult r = create_project("demo", _dir / "file");
    EXPECT_FALSE(r.ok);
}

TEST_F(ScaffoldTest, LocatorFindsRootFromSubdirectory) {
    ScaffoldResult r = create_project("demo", _dir);
    ASSERT_TRUE(r.ok);
    auto found = find_project_root(r.projectRoot / "src" / "systems");
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(fs::weakly_canonical(*found), fs::weakly_canonical(r.projectRoot));
}

TEST_F(ScaffoldTest, LocatorFindsRootFromRootItself) {
    ScaffoldResult r = create_project("demo", _dir);
    ASSERT_TRUE(r.ok);
    EXPECT_TRUE(find_project_root(r.projectRoot).has_value());
}

TEST_F(ScaffoldTest, LocatorReturnsNulloptWithoutManifest) {
    EXPECT_FALSE(find_project_root(_dir).has_value());
}

TEST_F(ScaffoldTest, LocatorHandlesMissingPath) {
    EXPECT_FALSE(find_project_root(_dir / "does" / "not" / "exist").has_value());
}
