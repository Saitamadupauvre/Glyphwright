#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>
#include "gw/Collider2D.hpp"
#include "gw/Hierarchy.hpp"
#include "gw/HierarchyManager.hpp"
#include "gw/WorldTransform.hpp"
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

namespace {

class Tree : public Scene {
protected:
    Tree() {
        a = world.createEntity();
        b = world.createEntity();
        c = world.createEntity();
        gw::HierarchyManager hierarchy(world);
        hierarchy.setParent(a, entity);
        hierarchy.setParent(b, entity);
        hierarchy.setParent(c, entity);
    }

    std::vector<gw::Entity> children(gw::Entity e) const { return gw::HierarchyManager::childrenOf(world, e); }

    gw::Entity a;
    gw::Entity b;
    gw::Entity c;
};

} // namespace

TEST_F(Tree, UndoingAParentDestroyRestoresTheWholeSubtreeInOrder) {
    const gw::Entity leaf = world.createEntity();
    gw::HierarchyManager(world).setParent(leaf, b);
    editor.destroyEntity(entity);
    EXPECT_EQ(world.aliveCount(), 0u);
    editor.undo();
    EXPECT_EQ(world.aliveCount(), 5u);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
    EXPECT_EQ(children(b), (std::vector<gw::Entity>{leaf}));
    EXPECT_FLOAT_EQ(x(), 1.0f);
    editor.redo();
    EXPECT_EQ(world.aliveCount(), 0u);
}

TEST_F(Tree, UndoingAChildDestroyRestoresItsSiblingPosition) {
    for (const gw::Entity target : {a, b, c}) {
        editor.destroyEntity(target);
        editor.undo();
        EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
        EXPECT_EQ(world.getComponent<gw::Hierarchy>(entity)->firstChild, a);
        EXPECT_EQ(world.getComponent<gw::Hierarchy>(entity)->lastChild, c);
    }
}

TEST_F(Tree, AnEntityWithACachedWorldTransformCanStillBeDestroyed) {
    world.addComponent<gw::WorldTransform>(entity, gw::WorldTransform{});
    editor.destroyEntity(entity);
    EXPECT_FALSE(world.isAlive(entity));
    editor.undo();
    EXPECT_TRUE(world.isAlive(entity));
}

TEST_F(Tree, RemovingTheHierarchyCanBeUndone) {
    gw::HierarchyManager(world).setParent(c, b);
    editor.removeComponent(b, "gw::Hierarchy");
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a}));
    EXPECT_EQ(gw::HierarchyManager::parentOf(world, c), gw::kInvalidEntity);
    editor.undo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b}));
    EXPECT_EQ(children(b), (std::vector<gw::Entity>{c}));
}

TEST_F(Tree, ReorderingCanBeUndoneAndRedone) {
    editor.setParent(c, entity, a);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{c, a, b}));
    editor.undo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
    editor.redo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{c, a, b}));
}

TEST_F(Tree, UndoingAFirstParentingRemovesTheAddedComponents) {
    const gw::Entity loose = world.createEntity();
    const gw::Entity owner = world.createEntity();
    editor.setParent(loose, owner);
    EXPECT_EQ(lastLine(), "move Entity 5 under Entity 6");
    editor.undo();
    EXPECT_EQ(world.getComponent<gw::Hierarchy>(loose), nullptr);
    EXPECT_EQ(world.getComponent<gw::Hierarchy>(owner), nullptr);
}

TEST_F(Tree, UnparentingCanBeUndone) {
    editor.setParent(b, gw::kInvalidEntity);
    EXPECT_EQ(lastLine(), "unparent Entity 3");
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, c}));
    editor.undo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
}

TEST_F(Tree, MovingToTheSamePlaceRecordsNothing) {
    editor.setParent(a, entity, b);
    editor.setParent(c, entity);
    EXPECT_FALSE(editor.hasUnsavedChanges());
    EXPECT_TRUE(log.empty());
}

TEST_F(Tree, ACycleIsRejectedAndReported) {
    editor.setParent(entity, a);
    EXPECT_EQ(lastLine(), "Error: cannot move Entity 1 there");
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Tree, ReparentingIsRefusedWhileLocked) {
    locked = true;
    editor.setParent(b, a);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
}

TEST_F(Tree, CreatingAChildAppendsItAndUndoesInOneStep) {
    const std::optional<gw::Entity> created = editor.createChildEntity(entity);
    ASSERT_TRUE(created.has_value());
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c, *created}));
    EXPECT_EQ(lastLine(), "create Entity 5 under Entity 1");
    editor.undo();
    EXPECT_FALSE(world.isAlive(*created));
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
    editor.redo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c, *created}));
}

TEST_F(Tree, UndoingTheFirstChildLeavesALeafWithoutAHierarchy) {
    const std::optional<gw::Entity> owner = editor.createEntity();
    ASSERT_TRUE(editor.createChildEntity(*owner).has_value());
    editor.undo();
    EXPECT_EQ(world.getComponent<gw::Hierarchy>(*owner), nullptr);
}

TEST_F(Tree, CreatingAChildOfADeadOrInvalidEntityCreatesNothing) {
    EXPECT_FALSE(editor.createChildEntity(gw::kInvalidEntity).has_value());
    EXPECT_FALSE(editor.createChildEntity(gw::Entity{999, 0}).has_value());
    EXPECT_EQ(world.aliveCount(), 4u);
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Tree, CreatingAChildIsRefusedWhileLocked) {
    locked = true;
    EXPECT_FALSE(editor.createChildEntity(entity).has_value());
    EXPECT_EQ(world.aliveCount(), 4u);
}

TEST_F(Tree, ParentChoicesExcludeSelfDescendantsAndTheCurrentParent) {
    gw::HierarchyManager(world).setParent(c, b);
    const std::vector<ParentChoice> choices = editor.parentChoices(b);
    ASSERT_EQ(choices.size(), 2u);
    EXPECT_EQ(choices[0].parent, gw::kInvalidEntity);
    EXPECT_EQ(choices[0].label, "None (top level)");
    EXPECT_EQ(choices[1].parent, a);
    EXPECT_EQ(choices[1].label, "Entity 2");
}

TEST_F(Tree, ATopLevelEntityIsNotOfferedNoneAndALoneEntityHasNoChoice) {
    EXPECT_TRUE(editor.parentChoices(entity).empty());
    EXPECT_TRUE(editor.parentChoices(gw::kInvalidEntity).empty());
}

TEST_F(Tree, MovingASiblingUpAndDownReordersAndUndoes) {
    editor.moveSibling(b, -1);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{b, a, c}));
    editor.moveSibling(b, 1);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
    editor.moveSibling(b, 1);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, c, b}));
    editor.undo();
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
}

TEST_F(Tree, MovingPastEitherEndRecordsNothing) {
    editor.moveSibling(a, -1);
    editor.moveSibling(c, 1);
    editor.moveSibling(b, 0);
    EXPECT_EQ(children(entity), (std::vector<gw::Entity>{a, b, c}));
    EXPECT_FALSE(editor.hasUnsavedChanges());
}

TEST_F(Tree, MovingATopLevelEntityIsReported) {
    editor.moveSibling(entity, 1);
    EXPECT_EQ(lastLine(), "Error: only child entities can be reordered");
    EXPECT_FALSE(editor.hasUnsavedChanges());
}
