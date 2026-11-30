#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include "gw/editor/session/default_renderer.hpp"

using namespace gw::editor::session;
namespace fs = std::filesystem;

TEST(DefaultRenderer, RequestedPathWins) {
    EXPECT_EQ(resolve_renderer_path("custom.dll", "bin"), fs::path("custom.dll"));
}

TEST(DefaultRenderer, EmptyRequestUsesTheDefaultRendererWhenPresent) {
    const fs::path directory = fs::temp_directory_path() / "gw_default_renderer_present";
    fs::create_directories(directory);
    std::ofstream(directory / GW_TEST_DEFAULT_RENDERER_FILE) << "x";
    EXPECT_EQ(resolve_renderer_path({}, directory), directory / GW_TEST_DEFAULT_RENDERER_FILE);
    fs::remove_all(directory);
}

TEST(DefaultRenderer, FallsBackToAsciiWhenTheDefaultIsMissing) {
    EXPECT_EQ(resolve_renderer_path({}, "no_such_directory"),
              fs::path("no_such_directory") / GW_TEST_FALLBACK_RENDERER_FILE);
}

TEST(DefaultRenderer, ExecutableDirectoryExists) {
    EXPECT_TRUE(fs::is_directory(executable_directory()));
}
