#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "gw/HierarchyManager.hpp"
#include "gw/World.hpp"
#include "gw/editor/model/EntityListCache.hpp"
#include "gw/editor/state/EditorController.hpp"
#include "gw/editor/state/editor_bindings.hpp"

using namespace gw::editor;
using gw::GameLoop;

namespace {

class FakeHost : public EditorHost {
public:
    const std::vector<EntityListEntry>& entities() override {
        if (noEntities) return empty;
        return cache.entries();
    }
    std::vector<PanelRow> propertyRows(std::optional<gw::Entity> selected) override {
        if (!selected) return {};
        PanelRow x{"x = 1", RowStyle::Normal, 1, {}, RowTarget{"Transform", "x"}};
        return {PanelRow{"Transform", RowStyle::Bold, 0, {x}, RowTarget{"Transform", ""}},
                PanelRow{"Sprite", RowStyle::Bold, 0, {PanelRow{"layer = 0", RowStyle::Normal, 1, {}}}}};
    }
    std::vector<PanelRow> projectRows() override {
        return {PanelRow{"src", RowStyle::Normal, 0, {PanelRow{"a.cpp", RowStyle::Normal, 1, {}}}},
                PanelRow{"project.json", RowStyle::Normal, 0, {}}};
    }
    size_t consoleLineCount() override { return consoleLines; }
    GameLoop::State playState() override { return play_; }

    void play() override {
        calls.push_back("play");
        play_ = GameLoop::State::Playing;
    }
    void togglePause() override {
        calls.push_back("pause");
        if (play_ == GameLoop::State::Playing) play_ = GameLoop::State::Paused;
        else if (play_ == GameLoop::State::Paused) play_ = GameLoop::State::Playing;
    }
    void stop() override {
        calls.push_back("stop");
        if (play_ != GameLoop::State::Stopped && onStopRestore) onStopRestore();
        play_ = GameLoop::State::Stopped;
    }
    void quit() override { calls.push_back("quit"); }
    void pressGameAction(std::string_view action) override { calls.push_back("game:" + std::string(action)); }
    void commitEdit(const std::string& text) override { calls.push_back("commit:" + text); }
    std::optional<std::string> beginFieldEdit(gw::Entity, const RowTarget& target) override {
        calls.push_back("begin:" + target.component + "." + target.field);
        return editText;
    }
    std::vector<std::string> addableComponents(gw::Entity) override { return addable; }
    void addComponent(gw::Entity entity, const std::string& name) override {
        calls.push_back("add:" + name + "@" + std::to_string(entity.id));
    }
    void removeComponent(gw::Entity entity, const std::string& name) override {
        calls.push_back("remove:" + name + "@" + std::to_string(entity.id));
    }
    std::optional<gw::Entity> createEntity() override {
        calls.push_back("create");
        if (locked) return std::nullopt;
        return world.createEntity();
    }
    void destroyEntity(gw::Entity entity) override {
        calls.push_back("destroy:" + std::to_string(entity.id));
        if (!locked) world.destroyEntity(entity);
    }
    std::optional<gw::Entity> createChildEntity(gw::Entity parent) override {
        calls.push_back("child@" + std::to_string(parent.id));
        if (locked) return std::nullopt;
        const gw::Entity created = world.createEntity();
        gw::HierarchyManager(world).setParent(created, parent);
        return created;
    }
    std::vector<ParentChoice> parentChoices(gw::Entity) override { return parents; }
    void setParent(gw::Entity child, gw::Entity parent) override {
        calls.push_back("parent:" + std::to_string(child.id) + "->" + std::to_string(parent.id));
        if (!locked) gw::HierarchyManager(world).setParent(child, parent);
    }
    void moveSibling(gw::Entity entity, int step) override {
        calls.push_back("move:" + std::to_string(entity.id) + ":" + std::to_string(step));
    }
    void undo() override { calls.push_back("undo"); }
    void redo() override { calls.push_back("redo"); }
    void saveScene() override { calls.push_back("save"); }

    std::optional<std::string> editText = "1";
    std::vector<std::string> addable{"gw::Sprite", "gw::Velocity"};
    bool locked = false;
    std::vector<ParentChoice> parents;

    gw::World world;
    EntityListCache cache{world};
    std::vector<EntityListEntry> empty;
    bool noEntities = false;
    size_t consoleLines = 0;
    GameLoop::State play_ = GameLoop::State::Stopped;
    std::function<void()> onStopRestore;
    std::vector<std::string> calls;
};

gw::InputActionMap game_map() {
    gw::InputActionMap map;
    EXPECT_TRUE(map.loadJson(R"({"contexts": {"Game": {"Move.Up": ["z"], "Move.Left": ["q"],
                                  "Move.Down": ["s"], "Move.Right": ["d"]}}})").ok);
    return map;
}

class Controller : public ::testing::Test {
protected:
    Controller() {
        a = host.world.createEntity();
        b = host.world.createEntity();
        c = host.world.createEntity();
    }

    EditorController& make() {
        _controller = std::make_unique<EditorController>(host, default_editor_bindings(), game_map());
        return *_controller;
    }

    static bool press(EditorController& controller, const char* key) {
        return controller.handleKey(*gw::parse_key_chord(key));
    }

    EditorController& capturing() {
        EditorController& controller = make();
        press(controller, "p");
        host.calls.clear();
        return controller;
    }

    FakeHost host;
    gw::Entity a, b, c;
    std::unique_ptr<EditorController> _controller;
};

} // namespace

TEST_F(Controller, StartsOnTheEntityListWithTheWorldRowSelected) {
    EditorController& controller = make();
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Entities);
    EXPECT_EQ(controller.state().selected, gw::kInvalidEntity);
}

TEST_F(Controller, ListKeysMoveTheSelectionWithArrowsAndVimKeysAndClamp) {
    EditorController& controller = make();
    press(controller, "j");
    EXPECT_EQ(controller.state().selected, a);
    press(controller, "Down");
    EXPECT_EQ(controller.state().selected, b);
    press(controller, "G");
    press(controller, "j");
    EXPECT_EQ(controller.state().selected, c);
    press(controller, "g");
    press(controller, "k");
    EXPECT_EQ(controller.state().selected, gw::kInvalidEntity);
}

TEST_F(Controller, OnlyTheFocusedPanelReceivesListActions) {
    EditorController& controller = make();
    press(controller, "3");
    press(controller, "j");
    EXPECT_EQ(controller.state().selected, gw::kInvalidEntity);
    EXPECT_EQ(controller.state().propertiesCursor, 1u);
}

TEST_F(Controller, UnboundKeyDoesNothing) {
    EditorController& controller = make();
    EXPECT_FALSE(press(controller, "x"));
    EXPECT_TRUE(host.calls.empty());
}

TEST_F(Controller, FocusNextAndPrevCycleThroughAllPanels) {
    EditorController& controller = make();
    for (const PanelId expected : {PanelId::Game, PanelId::Properties, PanelId::Bottom, PanelId::Entities}) {
        press(controller, "Tab");
        EXPECT_EQ(controller.state().focusedPanel, expected);
    }
    press(controller, "Shift+Tab");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Bottom);
}

TEST_F(Controller, SpatialFocusFollowsTheLayoutAndReturnsFromTheBottom) {
    EditorController& controller = make();
    press(controller, "H");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Entities);
    press(controller, "L");
    press(controller, "L");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Properties);
    press(controller, "J");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Bottom);
    press(controller, "K");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Properties);
}

TEST_F(Controller, EmptyEntityListIsSafe) {
    host.noEntities = true;
    EditorController& controller = make();
    EXPECT_FALSE(controller.state().selected);
    for (const char* key : {"j", "k", "g", "G"}) press(controller, key);
    EXPECT_FALSE(controller.state().selected);
    EXPECT_EQ(controller.state().entityCursor, 0u);
}

TEST_F(Controller, SelectionFollowsTheHandleWhenTheListShifts) {
    EditorController& controller = make();
    press(controller, "G");
    host.world.destroyEntity(a);
    controller.sync();
    EXPECT_EQ(controller.state().selected, c);
    EXPECT_EQ(controller.state().entityCursor, 2u);
}

TEST_F(Controller, DestroyingTheSelectedEntityClearsTheSelectionWithoutPickingANeighbor) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "j");
    host.world.destroyEntity(b);
    controller.sync();
    EXPECT_FALSE(controller.state().selected);
    EXPECT_TRUE(controller.propertyTree().empty());
    press(controller, "j");
    EXPECT_EQ(controller.state().selected, c);
}

TEST_F(Controller, AReusedEntityIdDoesNotInheritTheSelection) {
    EditorController& controller = make();
    press(controller, "j");
    host.world.destroyEntity(a);
    const gw::Entity reused = host.world.createEntity();
    ASSERT_EQ(reused.id, a.id);
    controller.sync();
    EXPECT_FALSE(controller.state().selected);
}

TEST_F(Controller, StopRestoresTheSelectionMadeBeforePlayEvenWhenIdsAreReset) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "j");
    press(controller, "p");
    controller.clickRow(PanelId::Entities, 3);
    host.onStopRestore = [this] {
        host.world.clear();
        for (int i = 0; i < 3; ++i) host.world.createEntity();
    };
    press(controller, "s");
    ASSERT_TRUE(controller.state().selected);
    ASSERT_EQ(host.play_, GameLoop::State::Stopped);
    EXPECT_EQ(controller.state().entityCursor, 2u);
    EXPECT_EQ(*controller.state().selected, host.cache.entries()[2].entity);
}

TEST_F(Controller, PropertiesCollapseAndExpandAComponent) {
    EditorController& controller = make();
    press(controller, "3");
    EXPECT_EQ(controller.propertyTree().size(), 4u);
    press(controller, "h");
    EXPECT_EQ(controller.propertyTree().size(), 3u);
    press(controller, "l");
    EXPECT_EQ(controller.propertyTree().size(), 4u);
    press(controller, "j");
    press(controller, "h");
    EXPECT_EQ(controller.state().propertiesCursor, 0u);
}

TEST_F(Controller, ProjectFoldersStartCollapsedAndTabsSwitch) {
    EditorController& controller = make();
    press(controller, "4");
    press(controller, "]");
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Project);
    EXPECT_EQ(controller.projectTree().size(), 2u);
    press(controller, "l");
    EXPECT_EQ(controller.projectTree().size(), 3u);
    press(controller, "[");
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Console);
}

TEST_F(Controller, ConsoleStopsFollowingWhenScrolledUpAndResumesAtTheBottom) {
    host.consoleLines = 5;
    EditorController& controller = make();
    press(controller, "4");
    press(controller, "k");
    EXPECT_FALSE(controller.state().consoleFollow);
    EXPECT_EQ(controller.state().consoleCursor, 3u);
    press(controller, "G");
    EXPECT_TRUE(controller.state().consoleFollow);
}

TEST_F(Controller, ResizeKeysAreClamped) {
    EditorController& controller = make();
    for (int i = 0; i < 40; ++i) press(controller, "-");
    EXPECT_EQ(controller.state().panes.left, 10);
    press(controller, "+");
    EXPECT_EQ(controller.state().panes.left, 12);
}

TEST_F(Controller, QuitAlwaysAsksAndCanBeCancelled) {
    EditorController& controller = make();
    press(controller, "q");
    EXPECT_EQ(controller.state().overlay, Overlay::ConfirmQuit);
    EXPECT_TRUE(host.calls.empty());
    press(controller, "p");
    EXPECT_TRUE(host.calls.empty());
    press(controller, "n");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    press(controller, "Ctrl+C");
    press(controller, "y");
    EXPECT_EQ(host.calls, std::vector<std::string>{"quit"});
}

TEST_F(Controller, EditingSwallowsEverythingExceptConfirmAndCancel) {
    EditorController& controller = make();
    controller.startEditing("v");
    for (const char* key : {"q", "p", "s", "j", ":", "Tab"}) EXPECT_TRUE(press(controller, key));
    EXPECT_TRUE(host.calls.empty());
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Entities);
    EXPECT_EQ(controller.state().editBuffer, "vqpsj:");
    press(controller, "Backspace");
    press(controller, "Enter");
    EXPECT_EQ(host.calls, std::vector<std::string>{"commit:vqpsj"});
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, CancellingAnEditCommitsNothing) {
    EditorController& controller = make();
    controller.startEditing("abc");
    press(controller, "Escape");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    EXPECT_TRUE(host.calls.empty());
}

TEST_F(Controller, PaletteFiltersByNameAndRunsTheSelection) {
    EditorController& controller = make();
    press(controller, ":");
    for (const char* key : {"p", "l", "a", "y", ".", "s", "t", "a"}) press(controller, key);
    ASSERT_EQ(controller.paletteEntries().size(), 1u);
    EXPECT_EQ(controller.paletteEntries()[0].action, "Play.Start");
    press(controller, "Enter");
    EXPECT_EQ(host.calls, std::vector<std::string>{"play"});
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, PaletteRunsAPanelActionOnItsPanelAndSurvivesNoMatch) {
    EditorController& controller = make();
    press(controller, "Ctrl+P");
    for (const char* key : {"z", "z", "z"}) press(controller, key);
    EXPECT_TRUE(controller.paletteEntries().empty());
    press(controller, "Down");
    press(controller, "Enter");
    EXPECT_EQ(controller.state().overlay, Overlay::None);

    press(controller, ":");
    for (const char* key : {"p", "r", "o", "j", "e", "c", "t"}) press(controller, key);
    press(controller, "Enter");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Bottom);
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Project);
}

TEST_F(Controller, StartingTheGameGivesItTheKeyboardAtOnce) {
    EditorController& controller = make();
    press(controller, "p");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Game);
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
    press(controller, "q");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    EXPECT_EQ(host.calls, (std::vector<std::string>{"play", "game:Move.Left"}));
}

TEST_F(Controller, AGameStartedLaterByTheBuildAlsoTakesTheKeyboard) {
    EditorController& controller = make();
    host.play_ = GameLoop::State::Playing;
    controller.sync();
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Game);
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
}

TEST_F(Controller, TheGamePanelDoesNotCaptureWhileStoppedOrPaused) {
    EditorController& controller = make();
    press(controller, "2");
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
    EXPECT_FALSE(press(controller, "Enter"));
    host.play_ = GameLoop::State::Paused;
    controller.sync();
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
}

TEST_F(Controller, CaptureSendsGameKeysToTheGameAndNotToTheEditor) {
    EditorController& controller = capturing();
    for (const char* key : {"z", "q", "s", "d", "p", "Tab"}) EXPECT_TRUE(press(controller, key));
    EXPECT_EQ(host.calls, (std::vector<std::string>{"game:Move.Up", "game:Move.Left", "game:Move.Down",
                                                    "game:Move.Right"}));
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Game);
}

TEST_F(Controller, CommandKeyThenPausePausesAndResumeCapturesAgain) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    EXPECT_EQ(controller.state().capture, CaptureMode::Command);
    press(controller, "o");
    EXPECT_EQ(host.calls, std::vector<std::string>{"pause"});
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
    press(controller, "o");
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
}

TEST_F(Controller, CommandKeyThenStopStopsAndReleasesTheKeyboard) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    press(controller, "s");
    EXPECT_EQ(host.calls, std::vector<std::string>{"stop"});
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
}

TEST_F(Controller, CommandKeyThenQuitAsksAndCancelReturnsToTheGame) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    press(controller, "q");
    EXPECT_EQ(controller.state().overlay, Overlay::ConfirmQuit);
    press(controller, "Escape");
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
    press(controller, "z");
    EXPECT_EQ(host.calls, std::vector<std::string>{"game:Move.Up"});
}

TEST_F(Controller, CommandKeyAcceptsAnyEditorKeyAndCanLeaveTheGamePanel) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    press(controller, "1");
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Entities);
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
    press(controller, "j");
    EXPECT_TRUE(host.calls.empty());
    press(controller, "2");
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
}

TEST_F(Controller, CommandKeyThenPaletteReturnsToTheGameWhenClosed) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    press(controller, ":");
    EXPECT_EQ(controller.state().overlay, Overlay::Palette);
    press(controller, "z");
    EXPECT_EQ(controller.state().paletteQuery, "z");
    press(controller, "Escape");
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
}

TEST_F(Controller, AKeyThatIsNotAnEditorKeyAfterTheCommandKeyIsDiscarded) {
    EditorController& controller = capturing();
    press(controller, "Enter");
    press(controller, "z");
    EXPECT_TRUE(host.calls.empty());
    EXPECT_EQ(controller.state().capture, CaptureMode::Capture);
}

TEST_F(Controller, TabsSwitchWithPlainKeysInBothDirections) {
    EditorController& controller = make();
    press(controller, "4");
    press(controller, "t");
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Project);
    press(controller, "t");
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Console);
    press(controller, "Right");
    EXPECT_EQ(controller.state().bottomTab, BottomTab::Project);
}

TEST_F(Controller, ClickingAnotherPanelReleasesTheCapture) {
    EditorController& controller = capturing();
    controller.clickRow(PanelId::Entities, 1);
    EXPECT_EQ(controller.state().capture, CaptureMode::None);
    EXPECT_EQ(controller.state().selected, a);
}

TEST_F(Controller, ScrollingDoesNotMoveFocus) {
    EditorController& controller = make();
    controller.scrollPanel(PanelId::Properties, 1);
    EXPECT_EQ(controller.state().focusedPanel, PanelId::Entities);
    EXPECT_EQ(controller.state().propertiesCursor, 1u);
}

TEST_F(Controller, RebindingChangesBehaviorWithoutCodeChanges) {
    gw::InputActionMap map = default_editor_bindings();
    ASSERT_TRUE(map.applyOverridesJson(R"({"contexts": {"Entities": {"List.Down": ["n"]}}})").ok);
    EditorController controller(host, map);
    press(controller, "j");
    EXPECT_EQ(controller.state().selected, gw::kInvalidEntity);
    press(controller, "n");
    EXPECT_EQ(controller.state().selected, a);
}

TEST_F(Controller, EveryDefaultActionIsReachableWithoutAModifier) {
    const gw::InputActionMap map = default_editor_bindings();
    for (const gw::InputContextBindings& context : map.contexts()) {
        for (const gw::InputBinding& binding : context.bindings) {
            if (binding.action == "Focus.Prev" || binding.action.rfind("Focus.", 0) == 0) continue;
            bool plain = false;
            for (const gw::KeyChord& chord : binding.chords) plain = plain || chord.mods == gw::mod::None;
            EXPECT_TRUE(plain) << context.context << " " << binding.action;
        }
    }
}

TEST(EntityListCacheTest, RebuildsOnlyWhenTheWorldChanges) {
    gw::World world;
    EntityListCache cache(world);
    cache.entries();
    cache.entries();
    EXPECT_EQ(cache.rebuildCount(), 1u);
    world.createEntity();
    EXPECT_EQ(cache.entries().size(), 2u);
    world.clear();
    EXPECT_EQ(cache.entries().size(), 1u);
    EXPECT_EQ(cache.rebuildCount(), 3u);
}

TEST_F(Controller, EnterOnAFieldOpensTheEditorWithItsValueAndCommits) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "3");
    press(controller, "j");
    press(controller, "Enter");
    EXPECT_EQ(controller.state().overlay, Overlay::Editing);
    EXPECT_EQ(controller.state().editBuffer, "1");
    press(controller, "2");
    press(controller, "Enter");
    EXPECT_EQ(host.calls, (std::vector<std::string>{"begin:Transform.x", "commit:12"}));
}

TEST_F(Controller, EnterDoesNothingOnAHeaderRowOrWithoutAnEntity) {
    EditorController& controller = make();
    press(controller, "3");
    press(controller, "j");
    press(controller, "Enter");
    press(controller, "1");
    press(controller, "j");
    press(controller, "3");
    press(controller, "Enter");
    EXPECT_TRUE(host.calls.empty());
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, NoEditorOpensWhenTheHostHasNothingToEdit) {
    host.editText.reset();
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "3");
    press(controller, "j");
    press(controller, "Enter");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, TheComponentPickerFiltersAndAddsToTheSelection) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "3");
    press(controller, "a");
    ASSERT_EQ(controller.state().overlay, Overlay::AddComponent);
    EXPECT_EQ(controller.paletteEntries().size(), 2u);
    for (const char* key : {"v", "e", "l"}) press(controller, key);
    ASSERT_EQ(controller.paletteEntries().size(), 1u);
    press(controller, "Enter");
    EXPECT_EQ(host.calls, std::vector<std::string>{"add:gw::Velocity@1"});
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, CancellingOrAnEmptyComponentPickerAddsNothing) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "3");
    press(controller, "a");
    press(controller, "Escape");
    host.addable.clear();
    press(controller, "a");
    press(controller, "Down");
    press(controller, "Enter");
    EXPECT_TRUE(host.calls.empty());
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(Controller, DeleteInPropertiesRemovesTheComponentUnderTheCursor) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "3");
    press(controller, "j");
    press(controller, "d");
    EXPECT_EQ(host.calls, std::vector<std::string>{"remove:Transform@1"});
}

TEST_F(Controller, AInTheEntityListCreatesAndSelectsAnEntity) {
    EditorController& controller = make();
    press(controller, "a");
    EXPECT_EQ(host.calls, std::vector<std::string>{"create"});
    EXPECT_EQ(controller.state().selected, (gw::Entity{4, 0}));
}

TEST_F(Controller, DeleteInTheEntityListDestroysAndSelectsTheNextEntity) {
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "d");
    EXPECT_EQ(host.calls, std::vector<std::string>{"destroy:1"});
    EXPECT_EQ(controller.state().selected, b);
}

TEST_F(Controller, DeleteIgnoresTheWorldRow) {
    EditorController& controller = make();
    press(controller, "d");
    EXPECT_TRUE(host.calls.empty());
}

TEST_F(Controller, ARefusedDestroyKeepsTheSelection) {
    host.locked = true;
    EditorController& controller = make();
    press(controller, "j");
    press(controller, "d");
    EXPECT_EQ(controller.state().selected, a);
}

TEST_F(Controller, HistoryAndSaveKeysWorkFromAnyPanel) {
    EditorController& controller = make();
    for (const char* key : {"u", "U", "Ctrl+R", "w", "Ctrl+S"}) press(controller, key);
    EXPECT_EQ(host.calls, (std::vector<std::string>{"undo", "redo", "redo", "save", "save"}));
}

TEST_F(Controller, CtrlZUndoesAndCtrlShiftZRedoes) {
    EditorController& controller = make();
    press(controller, "Ctrl+Z");
    press(controller, "Ctrl+Shift+Z");
    EXPECT_EQ(host.calls, (std::vector<std::string>{"undo", "redo"}));
}

namespace {

class EntityTree : public ::testing::Test {
protected:
    EntityTree() {
        owner = host.world.createEntity();
        child = host.world.createEntity();
        leaf = host.world.createEntity();
        other = host.world.createEntity();
        gw::HierarchyManager hierarchy(host.world);
        hierarchy.setParent(child, owner);
        hierarchy.setParent(leaf, child);
    }

    std::vector<gw::Entity> visible() {
        std::vector<gw::Entity> result;
        for (const EntityListEntry& entry : controller.visibleEntities()) {
            if (!entry.isWorld) result.push_back(entry.entity);
        }
        return result;
    }

    void press(const char* chord) { controller.handleKey(*gw::parse_key_chord(chord)); }

    FakeHost host;
    gw::Entity owner;
    gw::Entity child;
    gw::Entity leaf;
    gw::Entity other;
    EditorController controller{host, default_editor_bindings()};
};

} // namespace

TEST_F(EntityTree, TheTreeStartsExpanded) {
    EXPECT_EQ(visible(), (std::vector<gw::Entity>{owner, child, leaf, other}));
}

TEST_F(EntityTree, CollapsingHidesTheWholeSubtreeAndExpandingRestoresIt) {
    controller.clickRow(PanelId::Entities, 1);
    press("Left");
    press("Left");
    EXPECT_EQ(visible(), (std::vector<gw::Entity>{owner, other}));
    press("Down");
    EXPECT_EQ(controller.state().selected, other);
    press("Up");
    press("Right");
    EXPECT_EQ(visible(), (std::vector<gw::Entity>{owner, child, leaf, other}));
}

TEST_F(EntityTree, CollapsingALeafSelectsItsParent) {
    controller.clickRow(PanelId::Entities, 3);
    ASSERT_EQ(controller.state().selected, leaf);
    press("Left");
    EXPECT_EQ(controller.state().selected, child);
}

TEST_F(EntityTree, ClickingTheSelectedParentAgainTogglesIt) {
    controller.clickRow(PanelId::Entities, 1);
    EXPECT_EQ(visible().size(), 4u);
    controller.clickRow(PanelId::Entities, 1);
    EXPECT_EQ(visible().size(), 2u);
    controller.clickRow(PanelId::Entities, 1);
    EXPECT_EQ(visible().size(), 4u);
}

TEST_F(EntityTree, AHiddenSelectionIsRevealed) {
    controller.clickRow(PanelId::Entities, 4);
    controller.clickRow(PanelId::Entities, 1);
    press("Left");
    controller.clickRow(PanelId::Entities, 2);
    ASSERT_EQ(controller.state().selected, other);

    ASSERT_TRUE(gw::HierarchyManager(host.world).setParent(other, child));
    controller.sync();
    EXPECT_EQ(controller.state().selected, other);
    EXPECT_EQ(visible(), (std::vector<gw::Entity>{owner, child, leaf, other}));
}

TEST_F(EntityTree, DeletingACollapsedParentSelectsARemainingRow) {
    controller.clickRow(PanelId::Entities, 1);
    press("Left");
    press("d");
    EXPECT_EQ(visible(), (std::vector<gw::Entity>{other}));
    EXPECT_EQ(controller.state().selected, other);
}

TEST_F(EntityTree, ShiftACreatesASelectedChildEvenUnderACollapsedParent) {
    controller.clickRow(PanelId::Entities, 1);
    press("Left");
    press("A");
    ASSERT_TRUE(controller.state().selected.has_value());
    EXPECT_EQ(gw::HierarchyManager::parentOf(host.world, *controller.state().selected), owner);
    EXPECT_EQ(visible().size(), 5u);
    EXPECT_EQ(controller.visibleEntities()[controller.state().entityCursor].entity, *controller.state().selected);
}

TEST_F(EntityTree, TheWorldRowIgnoresHierarchyKeys) {
    controller.clickRow(PanelId::Entities, 0);
    host.calls.clear();
    press("A");
    press("m");
    press("[");
    press("]");
    EXPECT_TRUE(host.calls.empty());
    EXPECT_EQ(controller.state().overlay, Overlay::None);
}

TEST_F(EntityTree, BracketsMoveTheSelectedEntity) {
    controller.clickRow(PanelId::Entities, 2);
    host.calls.clear();
    press("[");
    press("]");
    EXPECT_EQ(host.calls, (std::vector<std::string>{"move:2:-1", "move:2:1"}));
}

TEST_F(EntityTree, ThePickerFiltersByTypingAndAppliesTheChoice) {
    host.parents = {ParentChoice{gw::kInvalidEntity, "None (top level)"}, ParentChoice{owner, "Entity 1"},
                    ParentChoice{other, "Entity 4"}};
    controller.clickRow(PanelId::Entities, 3);
    press("m");
    ASSERT_EQ(controller.state().overlay, Overlay::SetParent);
    EXPECT_EQ(controller.paletteEntries().size(), 3u);
    press("4");
    ASSERT_EQ(controller.paletteEntries().size(), 1u);
    press("Enter");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    EXPECT_EQ(host.calls.back(), "parent:3->4");
    EXPECT_EQ(controller.state().selected, leaf);
}

TEST_F(EntityTree, CancellingOrConfirmingAnEmptyPickerChangesNothing) {
    controller.clickRow(PanelId::Entities, 1);
    host.calls.clear();
    press("m");
    press("Enter");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    press("m");
    press("Escape");
    EXPECT_EQ(controller.state().overlay, Overlay::None);
    EXPECT_TRUE(host.calls.empty());
}
