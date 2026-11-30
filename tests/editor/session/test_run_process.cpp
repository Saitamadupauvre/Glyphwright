#include <gtest/gtest.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include "gw/editor/session/GameBuilder.hpp"
#include "gw/editor/session/run_process.hpp"

using namespace gw::editor::session;
namespace fs = std::filesystem;

namespace {

class RunProcessTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        _dir = fs::temp_directory_path() / ("gw run process " + std::to_string(stamp));
        fs::create_directories(_dir);
        _log = _dir / "out.log";
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(_dir, ec);
    }

    std::string output() {
        std::ifstream file(_log, std::ios::binary);
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    const std::string _cmake = default_build_settings().cmakeCommand;
    fs::path _dir;
    fs::path _log;
};

}

TEST_F(RunProcessTest, EmptyCommandFails) { EXPECT_EQ(run_process({}, _log), -1); }

TEST_F(RunProcessTest, UnwritableLogFails) {
    EXPECT_EQ(run_process({_cmake, "-E", "true"}, _dir / "missing" / "out.log"), -1);
}

TEST_F(RunProcessTest, ReturnsTheExitCode) {
    EXPECT_EQ(run_process({_cmake, "-E", "true"}, _log), 0);
    EXPECT_EQ(run_process({_cmake, "-E", "false"}, _log), 1);
}

TEST_F(RunProcessTest, MissingExecutableDoesNotSucceed) {
    EXPECT_NE(run_process({path_to_utf8(_dir / "nothing")}, _log), 0);
}

TEST_F(RunProcessTest, PassesArgumentsThroughUntouched) {
    const std::string spaced = "two words";
    const std::string quotes = "say \"hi\"";
    const std::string trailing = "C:\\some dir\\";
    const std::string symbols = "a&b|c%PATH%$HOME";
    ASSERT_EQ(run_process({_cmake, "-E", "echo", spaced, quotes, trailing, symbols}, _log), 0);
    EXPECT_NE(output().find(spaced + " " + quotes + " " + trailing + " " + symbols), std::string::npos) << output();
}

TEST_F(RunProcessTest, AppendsToTheLog) {
    ASSERT_EQ(run_process({_cmake, "-E", "echo", "first"}, _log), 0);
    ASSERT_EQ(run_process({_cmake, "-E", "echo", "second"}, _log), 0);
    const std::string text = output();
    ASSERT_NE(text.find("first"), std::string::npos) << text;
    EXPECT_LT(text.find("first"), text.find("second"));
}
