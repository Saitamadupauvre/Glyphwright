#include <gtest/gtest.h>
#include <memory>
#include "gw/editor/commands/CommandStack.hpp"

using namespace gw::editor;

namespace {

struct Probe {
    int value = 0;
    bool failExecute = false;
    bool failUndo = false;
    bool noChange = false;
};

class Increment : public Command {
public:
    explicit Increment(Probe& probe) : _probe(probe) {}

    CommandResult execute(gw::World&) override {
        if (_probe.failExecute) return CommandResult::failure("execute failed");
        if (_probe.noChange) return CommandResult::unchanged();
        ++_probe.value;
        return CommandResult::success();
    }
    CommandResult undo(gw::World&) override {
        if (_probe.failUndo) return CommandResult::failure("undo failed");
        --_probe.value;
        return CommandResult::success();
    }
    std::string description() const override { return "increment"; }

private:
    Probe& _probe;
};

class Stack : public ::testing::Test {
protected:
    CommandReport push() { return history.execute(std::make_unique<Increment>(probe)); }

    gw::World world;
    Probe probe;
    CommandStack history{world};
};

} // namespace

TEST_F(Stack, UndoWithNothingOnTheStackFailsWithoutSideEffects) {
    const CommandReport report = history.undo();
    EXPECT_FALSE(report.result.ok);
    EXPECT_EQ(report.result.error, "nothing to undo");
    EXPECT_EQ(history.redoCount(), 0u);
    EXPECT_FALSE(history.dirty());
}

TEST_F(Stack, RedoWithNothingUndoneFails) {
    push();
    const CommandReport report = history.redo();
    EXPECT_FALSE(report.result.ok);
    EXPECT_EQ(report.result.error, "nothing to redo");
    EXPECT_EQ(probe.value, 1);
}

TEST_F(Stack, UndoAndRedoWalkTheHistory) {
    push();
    push();
    history.undo();
    history.undo();
    EXPECT_EQ(probe.value, 0);
    EXPECT_FALSE(history.undo().result.ok);
    history.redo();
    history.redo();
    EXPECT_EQ(probe.value, 2);
}

TEST_F(Stack, ANewCommandClearsTheRedoBranch) {
    push();
    history.undo();
    ASSERT_EQ(history.redoCount(), 1u);
    push();
    EXPECT_EQ(history.redoCount(), 0u);
    EXPECT_FALSE(history.redo().result.ok);
    EXPECT_EQ(probe.value, 1);
}

TEST_F(Stack, AFailedOrUnchangedCommandKeepsTheRedoBranch) {
    push();
    history.undo();
    probe.failExecute = true;
    EXPECT_FALSE(push().result.ok);
    probe.failExecute = false;
    probe.noChange = true;
    EXPECT_TRUE(push().result.ok);
    EXPECT_EQ(history.undoCount(), 0u);
    EXPECT_EQ(history.redoCount(), 1u);
}

TEST_F(Stack, DirtyFollowsTheSavedPosition) {
    EXPECT_FALSE(history.dirty());
    push();
    EXPECT_TRUE(history.dirty());
    history.markSaved();
    EXPECT_FALSE(history.dirty());
    history.undo();
    EXPECT_TRUE(history.dirty());
    history.redo();
    EXPECT_FALSE(history.dirty());
}

TEST_F(Stack, UndoingBackToTheStartIsClean) {
    push();
    history.undo();
    EXPECT_FALSE(history.dirty());
}

TEST_F(Stack, ReplacingTheSavedBranchStaysDirty) {
    push();
    history.markSaved();
    history.undo();
    push();
    EXPECT_TRUE(history.dirty());
}

TEST_F(Stack, AFailedUndoDropsTheCommandAndStaysDirty) {
    push();
    probe.failUndo = true;
    EXPECT_FALSE(history.undo().result.ok);
    EXPECT_EQ(history.undoCount(), 0u);
    EXPECT_EQ(history.redoCount(), 0u);
    EXPECT_TRUE(history.dirty());
}

TEST_F(Stack, AFailedRedoDropsTheRestOfTheRedoBranch) {
    push();
    push();
    history.undo();
    history.undo();
    probe.failExecute = true;
    EXPECT_FALSE(history.redo().result.ok);
    EXPECT_EQ(history.redoCount(), 0u);
}
