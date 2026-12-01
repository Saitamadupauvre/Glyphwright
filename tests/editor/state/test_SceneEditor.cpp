#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>
#include "gw/Collider2D.hpp"
#include "gw/Hierarchy.hpp"
#include "gw/Sprite.hpp"
#include "gw/Transform.hpp"
#include "gw/editor/session/Project.hpp"
#include "gw/editor/state/SceneEditor.hpp"

using namespace gw::editor;

namespace {

const RowTarget kTransformX{"gw::Transform", "x"};

class Scene : public ::testing::Test {
protected:
    Scene() {
        entity = world.createEntity();
        world.addComponent(entity, gw::Transform{1.0f, 2.0f, 0.0f, 3.0f, 4.0f});
    }

    float x() { return world.getComponent<gw::Transform>(entity)->x; }
    const std::string& lastLine() const { return log.back(); }
    bool lastLineIsError() const { return !log.empty() && log.back().rfind("Error: ", 0) == 0; }

    gw::World world;
    gw::Entity entity;
    std::vector<std::string> log;
    bool locked = false;
    std::string saveError;
    int saves = 0;
    SceneEditor editor{world,
                       gw::ReflectionRegistry::instance(),
                       session::engine_component_types(),
                       [this](const std::string& line) { log.push_back(line); },
                       [this] { return locked; },
                       [this](const gw::World&) {
                           ++saves;
                           return saveError;
                       }};
};

} // namespace

TEST_F(Scene, AFieldEditCanBeUndoneAndRedoneAndIsLogged) {
    editor.setField(entity, kTransformX, "9");
    EXPECT_FLOAT_EQ(x(), 9.0f);
    EXPECT_EQ(lastLine(), "set gw::Transform.x = 9 on Entity 1");
    editor.undo();
    EXPECT_FLOAT_EQ(x(), 1.0f);
    EXPECT_EQ(lastLine(), "Undo: set gw::Transform.x = 9 on Entity 1");
    editor.redo();
    EXPECT_FLOAT_EQ(x(), 9.0f);
    EXPECT_EQ(lastLine(), "Redo: set gw::Transform.x = 9 on Entity 1");
}

TEST_F(Scene, UndoWithAnEmptyHistoryReportsAnError) {
    editor.undo();
    EXPECT_EQ(lastLine(), "Error: nothing to undo");
}

TEST_F(Scene, ANewEditAfterUndoDiscardsTheRedoBranch) {
    editor.setField(entity, kTransformX, "5");
    editor.undo();
    editor.setField(entity, kTransformX, "6");
    editor.redo();
    EXPECT_EQ(lastLine(), "Error: nothing to redo");
    EXPECT_FLOAT_EQ(x(), 6.0f);
}

TEST_F(Scene, InvalidInputChangesNothingAndIsNotRecorded) {
    editor.setField(entity, kTransformX, "abc");
    EXPECT_EQ(lastLine(), "Error: invalid value 'abc' for gw::Transform.x");
    EXPECT_FLOAT_EQ(x(), 1.0f);
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Scene, ConfirmingTheSameValueRecordsNothing) {
    editor.setField(entity, kTransformX, "1");
    EXPECT_TRUE(log.empty());
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Scene, EditingAFieldOnADestroyedEntityReportsAnError) {
    world.destroyEntity(entity);
    editor.setField(entity, kTransformX, "5");
    EXPECT_EQ(lastLine(), "Error: Entity 1 no longer exists");
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Scene, ACommitAfterTheEntityDiedReportsAnError) {
    ASSERT_TRUE(editor.beginFieldEdit(entity, kTransformX).has_value());
    world.destroyEntity(entity);
    editor.commitFieldEdit("5");
    EXPECT_TRUE(lastLineIsError());
}

TEST_F(Scene, UndoAfterTheEntityWasDestroyedOutsideTheHistoryReportsAnError) {
    editor.setField(entity, kTransformX, "5");
    world.destroyEntity(entity);
    editor.undo();
    EXPECT_EQ(lastLine(), "Error: Entity 1 no longer exists");
}

TEST_F(Scene, UnknownFieldAndMissingComponentAreRejected) {
    editor.setField(entity, {"gw::Transform", "nope"}, "1");
    EXPECT_EQ(lastLine(), "Error: gw::Transform has no field nope");
    editor.setField(entity, {"gw::Sprite", "layer"}, "1");
    EXPECT_EQ(lastLine(), "Error: Entity 1 has no gw::Sprite");
    editor.setField(entity, {"Missing", "x"}, "1");
    EXPECT_EQ(lastLine(), "Error: unknown component Missing");
}

TEST_F(Scene, BeginReturnsTheCurrentValueAndCommitAppliesOnce) {
    const std::optional<std::string> text = editor.beginFieldEdit(entity, kTransformX);
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(*text, "1");
    editor.commitFieldEdit("8");
    EXPECT_FLOAT_EQ(x(), 8.0f);
    editor.commitFieldEdit("12");
    EXPECT_FLOAT_EQ(x(), 8.0f);
}

TEST_F(Scene, ABooleanTogglesWithoutOpeningTheEditor) {
    world.addComponent(entity, gw::Collider2D{});
    const RowTarget trigger{"gw::Collider2D", "is_trigger"};
    EXPECT_FALSE(editor.beginFieldEdit(entity, trigger).has_value());
    EXPECT_TRUE(world.getComponent<gw::Collider2D>(entity)->is_trigger);
    editor.undo();
    EXPECT_FALSE(world.getComponent<gw::Collider2D>(entity)->is_trigger);
}

TEST_F(Scene, EntityReferencesCannotBeEdited) {
    world.addComponent(entity, gw::Hierarchy{});
    EXPECT_FALSE(editor.beginFieldEdit(entity, {"gw::Hierarchy", "parent"}).has_value());
    EXPECT_EQ(lastLine(), "Error: gw::Hierarchy.parent is read-only");
}

TEST_F(Scene, AddingAComponentUsesItsDefaultsAndCanBeUndone) {
    editor.addComponent(entity, "gw::Sprite");
    ASSERT_NE(world.getComponent<gw::Sprite>(entity), nullptr);
    EXPECT_EQ(world.getComponent<gw::Sprite>(entity)->color, 0xFFFFFFFFu);
    editor.undo();
    EXPECT_EQ(world.getComponent<gw::Sprite>(entity), nullptr);
}

TEST_F(Scene, AddingAComponentTwiceIsRejectedAndKeepsTheFirstValues) {
    editor.addComponent(entity, "gw::Transform");
    EXPECT_EQ(lastLine(), "Error: Entity 1 already has gw::Transform");
    EXPECT_FLOAT_EQ(x(), 1.0f);
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Scene, RemovingAMissingComponentIsRejected) {
    editor.removeComponent(entity, "gw::Sprite");
    EXPECT_EQ(lastLine(), "Error: Entity 1 has no gw::Sprite");
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Scene, UndoingARemovalRestoresTheValues) {
    editor.removeComponent(entity, "gw::Transform");
    EXPECT_EQ(world.getComponent<gw::Transform>(entity), nullptr);
    editor.undo();
    ASSERT_NE(world.getComponent<gw::Transform>(entity), nullptr);
    EXPECT_FLOAT_EQ(world.getComponent<gw::Transform>(entity)->scale_y, 4.0f);
}

TEST_F(Scene, AddableComponentsExcludeTheOnesAlreadyPresent) {
    const std::vector<std::string> names = editor.addableComponents(entity);
    EXPECT_EQ(std::count(names.begin(), names.end(), "gw::Transform"), 0);
    EXPECT_EQ(names.size(), session::engine_component_types().size() - 1);
    EXPECT_TRUE(editor.addableComponents(gw::kInvalidEntity).empty());
}

TEST_F(Scene, UndoingADestroyRestoresTheSameHandleSoOlderCommandsStillWork) {
    editor.setField(entity, kTransformX, "7");
    editor.destroyEntity(entity);
    EXPECT_FALSE(world.isAlive(entity));
    editor.undo();
    ASSERT_TRUE(world.isAlive(entity));
    EXPECT_FLOAT_EQ(x(), 7.0f);
    editor.undo();
    EXPECT_FLOAT_EQ(x(), 1.0f);
}

TEST_F(Scene, RedoingACreateRestoresTheSameHandleForLaterCommands) {
    const std::optional<gw::Entity> created = editor.createEntity();
    ASSERT_TRUE(created.has_value());
    editor.addComponent(*created, "gw::Transform");
    editor.undo();
    editor.undo();
    EXPECT_FALSE(world.isAlive(*created));
    editor.redo();
    editor.redo();
    EXPECT_TRUE(world.isAlive(*created));
    EXPECT_NE(world.getComponent<gw::Transform>(*created), nullptr);
}

TEST_F(Scene, ANewCreateAfterUndoingACreateWorks) {
    editor.createEntity();
    editor.undo();
    const std::optional<gw::Entity> second = editor.createEntity();
    ASSERT_TRUE(second.has_value());
    EXPECT_TRUE(world.isAlive(*second));
    EXPECT_EQ(world.aliveCount(), 2u);
}

TEST_F(Scene, DestroyingAnInvalidOrDeadEntityIsRejected) {
    editor.destroyEntity(gw::kInvalidEntity);
    EXPECT_TRUE(lastLineIsError());
    editor.destroyEntity(entity);
    editor.destroyEntity(entity);
    EXPECT_EQ(lastLine(), "Error: Entity 1 no longer exists");
    EXPECT_EQ(world.aliveCount(), 0u);
}

TEST_F(Scene, EditingIsRefusedWhileLocked) {
    editor.setField(entity, kTransformX, "5");
    locked = true;
    editor.setField(entity, kTransformX, "6");
    editor.addComponent(entity, "gw::Sprite");
    editor.removeComponent(entity, "gw::Transform");
    editor.destroyEntity(entity);
    EXPECT_FALSE(editor.createEntity().has_value());
    EXPECT_FALSE(editor.beginFieldEdit(entity, kTransformX).has_value());
    editor.undo();
    editor.redo();
    EXPECT_FALSE(editor.save());
    EXPECT_FLOAT_EQ(x(), 5.0f);
    EXPECT_EQ(world.aliveCount(), 1u);
    EXPECT_EQ(saves, 0);
    EXPECT_EQ(lastLine(), "Error: stop the game before editing the scene");
}

TEST_F(Scene, SavingClearsTheDirtyFlag) {
    editor.setField(entity, kTransformX, "5");
    EXPECT_TRUE(editor.hasUnsavedChanges());
    EXPECT_TRUE(editor.save());
    EXPECT_FALSE(editor.hasUnsavedChanges());
    EXPECT_EQ(lastLine(), "Scene saved");
}

TEST_F(Scene, AFailedSaveStaysDirty) {
    editor.setField(entity, kTransformX, "5");
    saveError = "disk full";
    EXPECT_FALSE(editor.save());
    EXPECT_TRUE(editor.hasUnsavedChanges());
    EXPECT_EQ(lastLine(), "Error: disk full");
}
