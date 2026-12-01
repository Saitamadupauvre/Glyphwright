#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "gw/input/InputActionMap.hpp"
#include "gw/input/InputContextStack.hpp"
#include "gw/editor/state/EditorHost.hpp"
#include "gw/editor/state/EditorState.hpp"
#include "gw/editor/state/tree_rows.hpp"

namespace gw::editor {

struct PaletteEntry {
    std::string context;
    std::string action;
    std::string keys;
    Entity target = kInvalidEntity;
};

class EditorController {
public:
    EditorController(EditorHost& host, InputActionMap editorMap, InputActionMap gameMap = {});

    const EditorState& state() const { return _state; }

    PaneSizes& paneSizes() { return _state.panes; }

    void setGameMap(InputActionMap gameMap) { _gameMap = std::move(gameMap); }

    bool handleKey(const KeyChord& chord);

    void sync();

    InputContextStack contextStack() const;

    std::vector<PaletteEntry> paletteEntries() const;

    std::vector<EntityListEntry> visibleEntities();
    bool entityExpanded(Entity entity) const;

    std::vector<TreeRow> propertyTree();
    std::vector<TreeRow> projectTree();

    void focusPanel(PanelId panel);
    void selectTab(BottomTab tab);
    void clickRow(PanelId panel, size_t index);
    void scrollPanel(PanelId panel, int delta);

    void startEditing(std::string initialText);

private:
    bool handleCapture(const KeyChord& chord);
    bool handleOverlayText(const KeyChord& chord);
    void execute(std::string_view context, std::string_view action);
    void executeGlobal(std::string_view action);
    void executePanel(std::string_view action);
    void executeOverlay(std::string_view action);
    void runPaletteSelection();
    bool choosingFromList() const;

    std::optional<Entity> selectedEntity() const;
    std::optional<RowTarget> cursorTarget();
    void editField();
    void openComponentPicker();
    void removeCursorComponent();
    void createEntity();
    void destroySelectedEntity();
    void createChildEntity();
    void openParentPicker();
    void openPicker(Overlay overlay);
    void moveSelectedSibling(int step);

    void moveFocus(std::string_view direction);
    void cycleFocus(int step);
    void resizeFocused(int step);

    void moveCursor(PanelId panel, int delta);
    void moveEntityCursor(int delta);
    void moveConsoleCursor(int delta);
    void setExpanded(bool expanded);
    void setEntityExpanded(bool expanded);
    void revealSelection();
    void selectEntity(size_t index);
    void restoreSelectionAfterStop();
    void updateCapture();

    EditorHost& _host;
    InputActionMap _editorMap;
    InputActionMap _gameMap;
    EditorState _state;
    std::optional<size_t> _stoppedSelection;
    std::vector<std::string> _componentChoices;
    std::vector<ParentChoice> _parentChoices;
};

} // namespace gw::editor
