#include <gtest/gtest.h>
#include "gw/editor/cli/cli.hpp"

using namespace gw::editor::cli;

namespace {

const ExitCommand* asExit(const Command& c) { return std::get_if<ExitCommand>(&c); }
const NewCommand* asNew(const Command& c) { return std::get_if<NewCommand>(&c); }
const OpenCommand* asOpen(const Command& c) { return std::get_if<OpenCommand>(&c); }

} // namespace

TEST(Cli, NoArgumentsOpensCurrentDirectory) {
    Command c = parse_command_line({"editor"});
    ASSERT_NE(asOpen(c), nullptr);
    EXPECT_EQ(asOpen(c)->projectPath, std::filesystem::path("."));
    EXPECT_TRUE(asOpen(c)->rendererLibraryPath.empty());
}

TEST(Cli, ProjectPathAndRendererAreParsed) {
    Command c = parse_command_line({"editor", "game", "--renderer", "r.dll"});
    ASSERT_NE(asOpen(c), nullptr);
    EXPECT_EQ(asOpen(c)->projectPath, std::filesystem::path("game"));
    EXPECT_EQ(asOpen(c)->rendererLibraryPath, std::filesystem::path("r.dll"));
}

TEST(Cli, NewUsesCurrentDirectoryByDefault) {
    Command c = parse_command_line({"editor", "new", "demo"});
    ASSERT_NE(asNew(c), nullptr);
    EXPECT_EQ(asNew(c)->name, "demo");
    EXPECT_EQ(asNew(c)->parentPath, std::filesystem::path("."));
}

TEST(Cli, NewAcceptsPathLongAndShortForms) {
    Command a = parse_command_line({"editor", "new", "demo", "--path", "out"});
    ASSERT_NE(asNew(a), nullptr);
    EXPECT_EQ(asNew(a)->parentPath, std::filesystem::path("out"));

    Command b = parse_command_line({"editor", "new", "demo", "--path=out2"});
    ASSERT_NE(asNew(b), nullptr);
    EXPECT_EQ(asNew(b)->parentPath, std::filesystem::path("out2"));

    Command d = parse_command_line({"editor", "new", "--path", "out3", "demo"});
    ASSERT_NE(asNew(d), nullptr);
    EXPECT_EQ(asNew(d)->name, "demo");
    EXPECT_EQ(asNew(d)->parentPath, std::filesystem::path("out3"));
}

TEST(Cli, NewWithoutNameIsAnError) {
    Command c = parse_command_line({"editor", "new"});
    ASSERT_NE(asExit(c), nullptr);
    EXPECT_NE(asExit(c)->code, 0);
    EXPECT_FALSE(asExit(c)->err.empty());
}

TEST(Cli, NewPathWithoutValueIsAnError) {
    Command c = parse_command_line({"editor", "new", "demo", "--path"});
    ASSERT_NE(asExit(c), nullptr);
    EXPECT_NE(asExit(c)->code, 0);
}

TEST(Cli, NewWithExtraPositionalIsAnError) {
    Command c = parse_command_line({"editor", "new", "a", "b"});
    ASSERT_NE(asExit(c), nullptr);
    EXPECT_NE(asExit(c)->code, 0);
}

TEST(Cli, TopLevelHelpListsSubcommands) {
    for (const char* flag : {"--help", "-h"}) {
        Command c = parse_command_line({"editor", flag});
        ASSERT_NE(asExit(c), nullptr);
        EXPECT_EQ(asExit(c)->code, 0);
        EXPECT_NE(asExit(c)->out.find("new"), std::string::npos);
        EXPECT_TRUE(asExit(c)->err.empty());
    }
}

TEST(Cli, NewHelpDescribesPathOption) {
    for (const char* flag : {"--help", "-h"}) {
        Command c = parse_command_line({"editor", "new", flag});
        ASSERT_NE(asExit(c), nullptr);
        EXPECT_EQ(asExit(c)->code, 0);
        EXPECT_NE(asExit(c)->out.find("--path"), std::string::npos);
    }
}

TEST(Cli, HelpWinsOverMissingRequiredName) {
    Command c = parse_command_line({"editor", "new", "--help"});
    ASSERT_NE(asExit(c), nullptr);
    EXPECT_EQ(asExit(c)->code, 0);
}

TEST(Cli, UnknownFlagIsAnError) {
    Command top = parse_command_line({"editor", "--bogus"});
    ASSERT_NE(asExit(top), nullptr);
    EXPECT_NE(asExit(top)->code, 0);

    Command sub = parse_command_line({"editor", "new", "demo", "--bogus"});
    ASSERT_NE(asExit(sub), nullptr);
    EXPECT_NE(asExit(sub)->code, 0);
}

TEST(Cli, EmptyArgumentListOpensEditor) {
    Command c = parse_command_line(std::vector<std::string>{});
    EXPECT_NE(asOpen(c), nullptr);
}
