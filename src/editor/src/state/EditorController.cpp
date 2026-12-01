#include "gw/editor/state/EditorController.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <climits>

namespace gw::editor {

namespace {

constexpr std::array<PanelId, 4> kFocusOrder{PanelId::Entities, PanelId::Game, PanelId::Properties, PanelId::Bottom};
constexpr std::array<std::string_view, 5> kPaletteContexts{"Global", "Entities", "Properties", "Console",
                                                           "Project"};
constexpr int kJump = INT_MAX / 2;

std::string panel_context(PanelId panel, BottomTab tab) {
    switch (panel) {
        case PanelId::Entities: return "Entities";
        case PanelId::Game: return "Game";
        case PanelId::Properties: return "Properties";
        case PanelId::Bottom: break;
    }
    return tab == BottomTab::Console ? "Console" : "Project";
}

size_t clamped_index(size_t index, int delta, size_t count) {
    if (count == 0) return 0;
    const long long target = static_cast<long long>(std::min(index, count - 1)) + delta;
    return static_cast<size_t>(std::clamp<long long>(target, 0, static_cast<long long>(count) - 1));
}

std::pair<uint32_t, uint32_t> collapse_key(Entity entity) { return {entity.id, entity.generation}; }

std::string lowercase(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

void erase_last_codepoint(std::string& text) {
    while (!text.empty()) {
        const auto last = static_cast<unsigned char>(text.back());
        text.pop_back();
        if ((last & 0xC0) != 0x80) return;
    }
}

} // namespace

EditorController::EditorController(EditorHost& host, InputActionMap editorMap, InputActionMap gameMap)
    : _host(host), _editorMap(std::move(editorMap)), _gameMap(std::move(gameMap)) {
    sync();
}

InputContextStack EditorController::contextStack() const {
    InputContextStack stack;
    stack.push("Global");
    if (_state.capture != CaptureMode::Command) {
        stack.push(panel_context(_state.focusedPanel, _state.bottomTab));
    }
    if (_state.capture == CaptureMode::Capture) stack.push("GameCapture", true);
    if (choosingFromList()) stack.push("Palette", true);
    if (_state.overlay == Overlay::Editing) stack.push("Editing", true);
    if (_state.overlay == Overlay::ConfirmQuit) stack.push("ConfirmQuit", true);
    return stack;
}

bool EditorController::handleKey(const KeyChord& chord) {
    sync();
    if (_state.overlay == Overlay::None && _state.capture != CaptureMode::None) return handleCapture(chord);

    const std::optional<ResolvedAction> resolved = contextStack().resolve(_editorMap, chord);
    if (!resolved) return handleOverlayText(chord);
    execute(resolved->context, resolved->action);
    sync();
    return true;
}

bool EditorController::handleCapture(const KeyChord& chord) {
    const std::optional<ResolvedAction> resolved = contextStack().resolve(_editorMap, chord);
    if (_state.capture == CaptureMode::Capture) {
        if (resolved && resolved->action == "Game.CommandKey") {
            _state.capture = CaptureMode::Command;
        } else if (const std::string* action = _gameMap.actionFor("Game", chord)) {
            _host.pressGameAction(*action);
        }
        return true;
    }

    _state.capture = CaptureMode::None;
    if (resolved) executeGlobal(resolved->action);
    sync();
    return true;
}

bool EditorController::handleOverlayText(const KeyChord& chord) {
    std::string* buffer = nullptr;
    if (choosingFromList()) buffer = &_state.paletteQuery;
    if (_state.overlay == Overlay::Editing) buffer = &_state.editBuffer;
    if (buffer == nullptr) return _state.overlay != Overlay::None;

    if (chord.isPrintable()) {
        append_utf8(*buffer, chord.key);
    } else if (chord.key == key::Backspace) {
        erase_last_codepoint(*buffer);
    } else {
        return true;
    }
    if (choosingFromList()) _state.paletteCursor = 0;
    return true;
}

void EditorController::execute(std::string_view context, std::string_view action) {
    if (context == "Global") {
        executeGlobal(action);
    } else if (_state.overlay != Overlay::None) {
        executeOverlay(action);
    } else {
        executePanel(action);
    }
}

void EditorController::executeGlobal(std::string_view action) {
    if (action == "Focus.Next") cycleFocus(1);
    else if (action == "Focus.Prev") cycleFocus(-1);
    else if (action == "Focus.Left" || action == "Focus.Right" || action == "Focus.Up" || action == "Focus.Down")
        moveFocus(action);
    else if (action == "Focus.Entities") focusPanel(PanelId::Entities);
    else if (action == "Focus.Game") focusPanel(PanelId::Game);
    else if (action == "Focus.Properties") focusPanel(PanelId::Properties);
    else if (action == "Focus.Bottom") focusPanel(PanelId::Bottom);
    else if (action == "Play.Start") _host.play();
    else if (action == "Play.Pause") _host.togglePause();
    else if (action == "Play.Stop") _host.stop();
    else if (action == "History.Undo") _host.undo();
    else if (action == "History.Redo") _host.redo();
    else if (action == "Scene.Save") _host.saveScene();
    else if (action == "Panel.Grow") resizeFocused(1);
    else if (action == "Panel.Shrink") resizeFocused(-1);
    else if (action == "App.Quit") _state.overlay = Overlay::ConfirmQuit;
    else if (action == "Palette.Open") {
        _state.overlay = Overlay::Palette;
        _state.paletteQuery.clear();
        _state.paletteCursor = 0;
    }
}

void EditorController::executeOverlay(std::string_view action) {
    if (action == "Quit.Confirm") {
        _host.quit();
    } else if (action == "Quit.Cancel" || action == "Palette.Cancel" || action == "Edit.Cancel") {
        _state.overlay = Overlay::None;
    } else if (action == "Palette.Up" || action == "Palette.Down") {
        _state.paletteCursor =
            clamped_index(_state.paletteCursor, action == "Palette.Up" ? -1 : 1, paletteEntries().size());
    } else if (action == "Palette.Confirm") {
        runPaletteSelection();
    } else if (action == "Edit.Confirm") {
        _state.overlay = Overlay::None;
        _host.commitEdit(_state.editBuffer);
    }
}

void EditorController::executePanel(std::string_view action) {
    const PanelId panel = _state.focusedPanel;
    if (action == "List.Up") moveCursor(panel, -1);
    else if (action == "List.Down") moveCursor(panel, 1);
    else if (action == "List.Top") moveCursor(panel, -kJump);
    else if (action == "List.Bottom") moveCursor(panel, kJump);
    else if (action == "List.Expand") setExpanded(true);
    else if (action == "List.Collapse") setExpanded(false);
    else if (action == "Field.Edit") editField();
    else if (action == "Component.Add") openComponentPicker();
    else if (action == "Component.Remove") removeCursorComponent();
    else if (action == "Entity.Create") createEntity();
    else if (action == "Entity.Delete") destroySelectedEntity();
    else if (action == "Entity.CreateChild") createChildEntity();
    else if (action == "Entity.Reparent") openParentPicker();
    else if (action == "Entity.MoveUp") moveSelectedSibling(-1);
    else if (action == "Entity.MoveDown") moveSelectedSibling(1);
    else if (action == "Tabs.Next" || action == "Tabs.Prev")
        selectTab(_state.bottomTab == BottomTab::Console ? BottomTab::Project : BottomTab::Console);
}

bool EditorController::choosingFromList() const {
    return _state.overlay == Overlay::Palette || _state.overlay == Overlay::AddComponent ||
           _state.overlay == Overlay::SetParent;
}

std::vector<PaletteEntry> EditorController::paletteEntries() const {
    const std::string query = lowercase(_state.paletteQuery);
    std::vector<PaletteEntry> entries;
    if (_state.overlay == Overlay::AddComponent) {
        for (const std::string& name : _componentChoices) {
            if (lowercase(name).find(query) != std::string::npos) entries.push_back(PaletteEntry{"Component", name, {}});
        }
        return entries;
    }
    if (_state.overlay == Overlay::SetParent) {
        for (const ParentChoice& choice : _parentChoices) {
            if (lowercase(choice.label).find(query) == std::string::npos) continue;
            entries.push_back(PaletteEntry{"Parent", choice.label, {}, choice.parent});
        }
        return entries;
    }
    for (const std::string_view contextName : kPaletteContexts) {
        const InputContextBindings* context = _editorMap.findContext(contextName);
        if (context == nullptr) continue;
        for (const InputBinding& binding : context->bindings) {
            if (binding.action == "Palette.Open") continue;
            if (lowercase(context->context + " " + binding.action).find(query) == std::string::npos) continue;
            std::string keys;
            for (const KeyChord& chord : binding.chords) keys += (keys.empty() ? "" : " ") + to_string(chord);
            entries.push_back(PaletteEntry{context->context, binding.action, keys});
        }
    }
    return entries;
}

void EditorController::runPaletteSelection() {
    const std::vector<PaletteEntry> entries = paletteEntries();
    const bool addingComponent = _state.overlay == Overlay::AddComponent;
    const bool settingParent = _state.overlay == Overlay::SetParent;
    _state.overlay = Overlay::None;
    if (_state.paletteCursor >= entries.size()) return;

    const PaletteEntry& entry = entries[_state.paletteCursor];
    if (addingComponent) {
        if (const std::optional<Entity> entity = selectedEntity()) _host.addComponent(*entity, entry.action);
        return;
    }
    if (settingParent) {
        if (const std::optional<Entity> entity = selectedEntity()) _host.setParent(*entity, entry.target);
        return;
    }
    if (entry.context == "Global") {
        executeGlobal(entry.action);
        return;
    }
    if (entry.context == "Entities") focusPanel(PanelId::Entities);
    if (entry.context == "Properties") focusPanel(PanelId::Properties);
    if (entry.context == "Console" || entry.context == "Project") {
        focusPanel(PanelId::Bottom);
        selectTab(entry.context == "Console" ? BottomTab::Console : BottomTab::Project);
    }
    executePanel(entry.action);
}

void EditorController::focusPanel(PanelId panel) {
    if (_state.overlay != Overlay::None) return;
    _state.focusedPanel = panel;
    if (panel != PanelId::Bottom) _state.lastTopPanel = panel;
    if (panel != PanelId::Game) _state.capture = CaptureMode::None;
}

void EditorController::cycleFocus(int step) {
    const auto current = std::find(kFocusOrder.begin(), kFocusOrder.end(), _state.focusedPanel);
    const int count = static_cast<int>(kFocusOrder.size());
    const int next = (static_cast<int>(current - kFocusOrder.begin()) + step + count) % count;
    focusPanel(kFocusOrder[static_cast<size_t>(next)]);
}

void EditorController::moveFocus(std::string_view direction) {
    const PanelId from = _state.focusedPanel;
    if (from == PanelId::Bottom) {
        if (direction == "Focus.Up") focusPanel(_state.lastTopPanel);
        return;
    }
    if (direction == "Focus.Down") focusPanel(PanelId::Bottom);
    if (direction == "Focus.Left" && from == PanelId::Game) focusPanel(PanelId::Entities);
    if (direction == "Focus.Left" && from == PanelId::Properties) focusPanel(PanelId::Game);
    if (direction == "Focus.Right" && from == PanelId::Entities) focusPanel(PanelId::Game);
    if (direction == "Focus.Right" && from == PanelId::Game) focusPanel(PanelId::Properties);
}

void EditorController::resizeFocused(int step) {
    const auto resize = [](int& size, int delta, int minimum, int maximum) {
        size = std::clamp(size + delta, minimum, maximum);
    };
    switch (_state.focusedPanel) {
        case PanelId::Entities: resize(_state.panes.left, 2 * step, 10, 200); break;
        case PanelId::Properties: resize(_state.panes.right, 2 * step, 10, 200); break;
        case PanelId::Bottom: resize(_state.panes.bottom, step, 3, 100); break;
        case PanelId::Game:
            resize(_state.panes.left, -2 * step, 10, 200);
            resize(_state.panes.right, -2 * step, 10, 200);
            break;
    }
}

void EditorController::selectTab(BottomTab tab) {
    if (_state.overlay != Overlay::None) return;
    _state.bottomTab = tab;
}

std::vector<EntityListEntry> EditorController::visibleEntities() {
    std::vector<EntityListEntry> visible;
    int hiddenBelow = INT_MAX;
    for (const EntityListEntry& entry : _host.entities()) {
        if (entry.depth > hiddenBelow) continue;
        hiddenBelow = entry.hasChildren && !entityExpanded(entry.entity) ? entry.depth : INT_MAX;
        visible.push_back(entry);
    }
    return visible;
}

bool EditorController::entityExpanded(Entity entity) const {
    return !_state.collapsedEntities.contains(collapse_key(entity));
}

void EditorController::revealSelection() {
    if (!_state.selected) return;
    const std::vector<EntityListEntry>& entries = _host.entities();
    const auto found = std::find_if(entries.begin(), entries.end(), [&](const EntityListEntry& entry) {
        return entry.entity == *_state.selected;
    });
    if (found == entries.end()) return;
    int depth = found->depth;
    for (auto it = found; depth > 0 && it != entries.begin();) {
        --it;
        if (it->depth >= depth) continue;
        depth = it->depth;
        _state.collapsedEntities.erase(collapse_key(it->entity));
    }
}

void EditorController::setEntityExpanded(bool expanded) {
    const std::vector<EntityListEntry> entries = visibleEntities();
    if (_state.entityCursor >= entries.size()) return;

    const EntityListEntry& entry = entries[_state.entityCursor];
    if (entry.hasChildren && entityExpanded(entry.entity) != expanded) {
        if (expanded) {
            _state.collapsedEntities.erase(collapse_key(entry.entity));
        } else {
            selectEntity(_state.entityCursor);
            _state.collapsedEntities.insert(collapse_key(entry.entity));
        }
        return;
    }
    if (expanded) return;
    for (size_t parent = _state.entityCursor; parent > 0; --parent) {
        if (entries[parent - 1].depth < entry.depth) {
            selectEntity(parent - 1);
            return;
        }
    }
}

std::vector<TreeRow> EditorController::propertyTree() {
    return flatten_rows(_host.propertyRows(_state.selected), _state.toggledProperties, true);
}

std::vector<TreeRow> EditorController::projectTree() {
    return flatten_rows(_host.projectRows(), _state.toggledProject, false);
}

void EditorController::moveCursor(PanelId panel, int delta) {
    switch (panel) {
        case PanelId::Entities: moveEntityCursor(delta); break;
        case PanelId::Properties:
            _state.propertiesCursor = clamped_index(_state.propertiesCursor, delta, propertyTree().size());
            break;
        case PanelId::Bottom:
            if (_state.bottomTab == BottomTab::Console) {
                moveConsoleCursor(delta);
            } else {
                _state.projectCursor = clamped_index(_state.projectCursor, delta, projectTree().size());
            }
            break;
        case PanelId::Game: break;
    }
}

void EditorController::moveEntityCursor(int delta) {
    const size_t count = visibleEntities().size();
    if (count == 0) return;
    const bool resumesAtCursor = !_state.selected && std::abs(delta) == 1;
    selectEntity(clamped_index(_state.entityCursor, resumesAtCursor ? 0 : delta, count));
}

void EditorController::moveConsoleCursor(int delta) {
    const size_t count = _host.consoleLineCount();
    if (count == 0) return;
    const size_t from = _state.consoleFollow ? count - 1 : _state.consoleCursor;
    _state.consoleCursor = clamped_index(from, delta, count);
    _state.consoleFollow = delta > 0 && _state.consoleCursor == count - 1;
}

void EditorController::selectEntity(size_t index) {
    const std::vector<EntityListEntry> entries = visibleEntities();
    if (index >= entries.size()) return;
    if (_state.selected != entries[index].entity) _state.propertiesCursor = 0;
    _state.entityCursor = index;
    _state.selected = entries[index].entity;
}

void EditorController::setExpanded(bool expanded) {
    if (_state.focusedPanel == PanelId::Entities) {
        setEntityExpanded(expanded);
        return;
    }
    const bool inProperties = _state.focusedPanel == PanelId::Properties;
    const bool inProject = _state.focusedPanel == PanelId::Bottom && _state.bottomTab == BottomTab::Project;
    if (!inProperties && !inProject) return;

    const std::vector<TreeRow> rows = inProperties ? propertyTree() : projectTree();
    size_t& cursor = inProperties ? _state.propertiesCursor : _state.projectCursor;
    std::set<std::string>& toggled = inProperties ? _state.toggledProperties : _state.toggledProject;
    if (cursor >= rows.size()) return;

    const TreeRow& row = rows[cursor];
    if (row.hasChildren && row.expanded != expanded) {
        if (!toggled.erase(row.id)) toggled.insert(row.id);
        return;
    }
    if (expanded) return;
    for (size_t parent = cursor; parent > 0; --parent) {
        if (rows[parent - 1].depth < row.depth) {
            cursor = parent - 1;
            return;
        }
    }
}

void EditorController::clickRow(PanelId panel, size_t index) {
    if (_state.overlay != Overlay::None) return;
    focusPanel(panel);
    if (panel == PanelId::Entities) {
        const std::vector<EntityListEntry> entries = visibleEntities();
        const bool again = index < entries.size() && _state.selected == entries[index].entity;
        selectEntity(index);
        if (again) setEntityExpanded(!entityExpanded(entries[index].entity));
    } else if (panel == PanelId::Properties) {
        const bool again = _state.propertiesCursor == index;
        _state.propertiesCursor = clamped_index(index, 0, propertyTree().size());
        if (again) {
            const std::vector<TreeRow> rows = propertyTree();
            if (index < rows.size()) setExpanded(!rows[index].expanded);
        }
    } else if (panel == PanelId::Bottom && _state.bottomTab == BottomTab::Project) {
        const bool again = _state.projectCursor == index;
        _state.projectCursor = clamped_index(index, 0, projectTree().size());
        if (again) {
            const std::vector<TreeRow> rows = projectTree();
            if (index < rows.size()) setExpanded(!rows[index].expanded);
        }
    }
    sync();
}

void EditorController::scrollPanel(PanelId panel, int delta) {
    if (_state.overlay != Overlay::None) return;
    moveCursor(panel, delta);
    sync();
}

std::optional<Entity> EditorController::selectedEntity() const {
    if (!_state.selected || *_state.selected == kInvalidEntity) return std::nullopt;
    return _state.selected;
}

std::optional<RowTarget> EditorController::cursorTarget() {
    const std::vector<TreeRow> rows = propertyTree();
    if (_state.propertiesCursor >= rows.size()) return std::nullopt;
    return rows[_state.propertiesCursor].target;
}

void EditorController::editField() {
    const std::optional<Entity> entity = selectedEntity();
    const std::optional<RowTarget> target = cursorTarget();
    if (!entity || !target || target->field.empty()) return;
    if (std::optional<std::string> text = _host.beginFieldEdit(*entity, *target)) startEditing(std::move(*text));
}

void EditorController::openComponentPicker() {
    const std::optional<Entity> entity = selectedEntity();
    if (!entity) return;
    _componentChoices = _host.addableComponents(*entity);
    openPicker(Overlay::AddComponent);
}

void EditorController::openPicker(Overlay overlay) {
    _state.overlay = overlay;
    _state.paletteQuery.clear();
    _state.paletteCursor = 0;
}

void EditorController::openParentPicker() {
    const std::optional<Entity> entity = selectedEntity();
    if (!entity) return;
    _parentChoices = _host.parentChoices(*entity);
    openPicker(Overlay::SetParent);
}

void EditorController::createChildEntity() {
    const std::optional<Entity> parent = selectedEntity();
    if (!parent) return;
    const std::optional<Entity> created = _host.createChildEntity(*parent);
    if (!created) return;
    _state.selected = *created;
    _state.propertiesCursor = 0;
}

void EditorController::moveSelectedSibling(int step) {
    if (const std::optional<Entity> entity = selectedEntity()) _host.moveSibling(*entity, step);
}

void EditorController::removeCursorComponent() {
    const std::optional<Entity> entity = selectedEntity();
    const std::optional<RowTarget> target = cursorTarget();
    if (!entity || !target) return;
    _host.removeComponent(*entity, target->component);
    _state.propertiesCursor = clamped_index(_state.propertiesCursor, 0, propertyTree().size());
}

void EditorController::createEntity() {
    const std::optional<Entity> created = _host.createEntity();
    if (!created) return;
    const std::vector<EntityListEntry> entries = visibleEntities();
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].entity == *created) selectEntity(i);
    }
}

void EditorController::destroySelectedEntity() {
    const std::optional<Entity> entity = selectedEntity();
    if (!entity) return;
    const size_t cursor = _state.entityCursor;
    _host.destroyEntity(*entity);
    sync();
    if (!_state.selected) selectEntity(clamped_index(cursor, 0, visibleEntities().size()));
}

void EditorController::startEditing(std::string initialText) {
    _state.capture = CaptureMode::None;
    _state.overlay = Overlay::Editing;
    _state.editBuffer = std::move(initialText);
}

void EditorController::restoreSelectionAfterStop() {
    const std::vector<EntityListEntry> entries = visibleEntities();
    _state.selected.reset();
    if (_stoppedSelection && *_stoppedSelection < entries.size()) {
        _state.entityCursor = *_stoppedSelection;
        _state.selected = entries[*_stoppedSelection].entity;
    }
}

void EditorController::updateCapture() {
    const bool gameHasKeyboard =
        _state.playState == GameLoop::State::Playing && _state.focusedPanel == PanelId::Game;
    if (!gameHasKeyboard) {
        _state.capture = CaptureMode::None;
    } else if (_state.capture == CaptureMode::None) {
        _state.capture = CaptureMode::Capture;
    }
}

void EditorController::sync() {
    const GameLoop::State playState = _host.playState();
    const GameLoop::State previous = _state.playState;
    _state.playState = playState;
    if (previous != GameLoop::State::Stopped && playState == GameLoop::State::Stopped) {
        restoreSelectionAfterStop();
    }
    if (previous == GameLoop::State::Stopped && playState == GameLoop::State::Playing) {
        _state.focusedPanel = PanelId::Game;
        _state.lastTopPanel = PanelId::Game;
    }
    updateCapture();

    revealSelection();
    const std::vector<EntityListEntry> entries = visibleEntities();
    if (_state.selected) {
        const auto found = std::find_if(entries.begin(), entries.end(), [&](const EntityListEntry& entry) {
            return entry.entity == *_state.selected;
        });
        if (found == entries.end()) {
            _state.selected.reset();
        } else {
            _state.entityCursor = static_cast<size_t>(found - entries.begin());
        }
    }
    _state.entityCursor = clamped_index(_state.entityCursor, 0, entries.size());

    if (playState == GameLoop::State::Stopped) {
        _stoppedSelection = _state.selected ? std::optional<size_t>(_state.entityCursor) : std::nullopt;
    }
}

} // namespace gw::editor
