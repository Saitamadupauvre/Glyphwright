#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include "gw/Entity.hpp"
#include "gw/GameLoop.hpp"

namespace gw::editor {

enum class PanelId { Entities, Game, Properties, Bottom };

enum class BottomTab { Console, Project };

enum class Overlay { None, Palette, AddComponent, SetParent, Editing, ConfirmQuit };

enum class CaptureMode { None, Capture, Command };

struct PaneSizes {
    int left = 30;
    int right = 40;
    int bottom = 12;
};

struct EditorState {
    PanelId focusedPanel = PanelId::Entities;
    PanelId lastTopPanel = PanelId::Entities;
    std::optional<Entity> selected = kInvalidEntity;
    GameLoop::State playState = GameLoop::State::Stopped;
    Overlay overlay = Overlay::None;
    CaptureMode capture = CaptureMode::None;
    BottomTab bottomTab = BottomTab::Console;

    size_t entityCursor = 0;
    size_t propertiesCursor = 0;
    size_t projectCursor = 0;
    size_t consoleCursor = 0;
    bool consoleFollow = true;
    std::set<std::string> toggledProperties;
    std::set<std::string> toggledProject;
    std::set<std::pair<uint32_t, uint32_t>> collapsedEntities;

    std::string paletteQuery;
    size_t paletteCursor = 0;
    std::string editBuffer;

    PaneSizes panes;
};

} // namespace gw::editor
