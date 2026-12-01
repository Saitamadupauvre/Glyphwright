#include "gw/editor/app/EditorApp.hpp"
#include <algorithm>
#include <string_view>
#include <thread>
#include "gw/DrawBuffer.hpp"
#include "gw/editor/app/border_highlight.hpp"
#include "gw/editor/app/console_input.hpp"
#include "gw/editor/app/event_key_chord.hpp"
#include "gw/editor/session/Project.hpp"
#include "gw/editor/state/editor_bindings.hpp"
#include "gw/input/InputState.hpp"

namespace gw::editor {

namespace {

constexpr auto kProjectRefresh = std::chrono::seconds(1);

ftxui::Element style_row(ftxui::Element element, RowStyle style) {
    switch (style) {
        case RowStyle::Bold: return element | ftxui::bold;
        case RowStyle::Dim: return element | ftxui::dim;
        case RowStyle::Normal: break;
    }
    return element;
}

ftxui::Element mark_cursor(ftxui::Element element, bool isCursor, bool focused) {
    if (!isCursor) return element;
    return element | (focused ? ftxui::inverted : ftxui::underlined) | ftxui::focus;
}

ftxui::Element scrollable(ftxui::Elements lines) {
    return ftxui::vbox(std::move(lines)) | ftxui::vscroll_indicator | ftxui::yframe | ftxui::flex;
}

std::optional<size_t> row_at(const std::vector<ftxui::Box>& rows, int x, int y) {
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].Contain(x, y)) return i;
    }
    return std::nullopt;
}

} // namespace

EditorApp::EditorApp(World& world, const ReflectionRegistry& registry, session::PlayController& playController,
                     std::vector<KnownType> knownTypes, std::filesystem::path projectRoot,
                     std::vector<KnownType> knownSingletonTypes,
                     std::filesystem::path rendererLibraryPath, session::PlayLauncher::BuildFn gameBuild,
                     std::filesystem::path scenePath)
    : _world(world),
      _play(playController),
      _launcher(playController, std::move(gameBuild)),
      _entityListPanel(world),
      _propertiesPanel(world, registry, std::move(knownTypes), std::move(knownSingletonTypes)),
      _folderPanel(std::move(projectRoot)),
      _sceneEditor(
          world, registry, session::engine_component_types(),
          [this](const std::string& line) { _consolePanel.log(line); },
          [this] { return _play.state() != GameLoop::State::Stopped; },
          scenePath.empty() ? SceneEditor::SaveFn{}
                            : SceneEditor::SaveFn{[&registry, scenePath](const World& scene) {
                                  return session::save_scene(scene, registry, scenePath);
                              }}) {
    if (!rendererLibraryPath.empty()) {
        if (!_rendererLoader.load(rendererLibraryPath, _viewportRect)) {
            _consolePanel.log("Error: cannot load renderer '" + rendererLibraryPath.string() + "'");
        }
    } else {
        _consolePanel.log("No renderer loaded: pass --renderer <path> to see the scene in the viewport.");
    }
    _editorMap = loadEditorMap(_folderPanel.root());
    _controller = std::make_unique<EditorController>(static_cast<EditorHost&>(*this), _editorMap);
    reloadGameMap();
}

InputActionMap EditorApp::loadEditorMap(const std::filesystem::path& projectRoot) {
    BindingsLoadResult loaded = load_editor_bindings(projectRoot);
    logAll(loaded.errors);
    return std::move(loaded.map);
}

void EditorApp::reloadGameMap() {
    BindingsLoadResult loaded = load_game_bindings(_folderPanel.root());
    logAll(loaded.errors);
    _controller->setGameMap(std::move(loaded.map));
}

const std::vector<EntityListEntry>& EditorApp::entities() { return _entityListPanel.entries(); }

std::vector<PanelRow> EditorApp::propertyRows(std::optional<Entity> selected) {
    return _propertiesPanel.view(selected).rows;
}

std::vector<PanelRow> EditorApp::projectRows() {
    const auto now = std::chrono::steady_clock::now();
    if (_projectRows.empty() || now - _projectRowsTime > kProjectRefresh) {
        _projectRows = _folderPanel.view().rows;
        _projectRowsTime = now;
    }
    return _projectRows;
}

size_t EditorApp::consoleLineCount() { return _consolePanel.view().rows.size(); }

GameLoop::State EditorApp::playState() { return _play.state(); }

const char* EditorApp::stateLabel() const {
    if (_launcher.building()) return "Building...";
    switch (_play.state()) {
        case GameLoop::State::Playing: return "Playing";
        case GameLoop::State::Paused: return "Paused";
        case GameLoop::State::Stopped: break;
    }
    return "Stopped";
}

void EditorApp::play() {
    if (_launcher.building()) return;
    if (_play.state() == GameLoop::State::Stopped) reloadGameMap();
    const session::LaunchStatus status = _launcher.requestPlay();
    _building = _launcher.busy();
    if (status == session::LaunchStatus::Building) _consolePanel.log("Building the game...");
    reportLaunch(status);
}

void EditorApp::onBuildPoll() {
    if (!_launcher.busy()) return;
    const session::LaunchStatus status = _launcher.poll();
    _building = _launcher.busy();
    reportLaunch(status);
}

void EditorApp::reportLaunch(session::LaunchStatus status) {
    if (status == session::LaunchStatus::Playing) {
        _lastFrame = std::chrono::steady_clock::now();
        _animating = true;
        _consolePanel.log("Play");
    } else if (status == session::LaunchStatus::Failed) {
        logError(_launcher.lastError());
    }
}

void EditorApp::logError(const std::string& message) {
    std::string_view rest = message;
    std::string prefix = "Error: ";
    while (!rest.empty()) {
        const size_t end = rest.find('\n');
        _consolePanel.log(prefix + std::string(rest.substr(0, end)));
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        prefix = "  ";
    }
}

void EditorApp::logAll(const std::vector<std::string>& errors) {
    for (const std::string& error : errors) logError(error);
}

void EditorApp::togglePause() {
    if (_play.state() == GameLoop::State::Playing) {
        _play.pause();
        _animating = false;
        _consolePanel.log("Pause");
    } else if (_play.state() == GameLoop::State::Paused) {
        _play.resume();
        _lastFrame = std::chrono::steady_clock::now();
        _animating = true;
        _consolePanel.log("Resume");
    }
}

void EditorApp::stop() {
    if (_launcher.cancel()) {
        _consolePanel.log("Play cancelled");
        return;
    }
    if (_play.state() == GameLoop::State::Stopped) return;
    _play.stop();
    _animating = false;
    _consolePanel.log("Stop: scene restored");
    if (!_play.lastError().empty()) logError(_play.lastError());
}

void EditorApp::quit() {
    if (_screen != nullptr) _screen->Exit();
}

void EditorApp::pressGameAction(std::string_view action) { _world.singleton<InputState>().press(action); }

void EditorApp::commitEdit(const std::string& text) { _sceneEditor.commitFieldEdit(text); }

std::optional<std::string> EditorApp::beginFieldEdit(Entity entity, const RowTarget& target) {
    return _sceneEditor.beginFieldEdit(entity, target);
}

std::vector<std::string> EditorApp::addableComponents(Entity entity) {
    return _sceneEditor.addableComponents(entity);
}

void EditorApp::addComponent(Entity entity, const std::string& name) { _sceneEditor.addComponent(entity, name); }

void EditorApp::removeComponent(Entity entity, const std::string& name) {
    _sceneEditor.removeComponent(entity, name);
}

std::optional<Entity> EditorApp::createEntity() { return _sceneEditor.createEntity(); }

void EditorApp::destroyEntity(Entity entity) { _sceneEditor.destroyEntity(entity); }

std::optional<Entity> EditorApp::createChildEntity(Entity parent) { return _sceneEditor.createChildEntity(parent); }

std::vector<ParentChoice> EditorApp::parentChoices(Entity entity) { return _sceneEditor.parentChoices(entity); }

void EditorApp::setParent(Entity child, Entity parent) { _sceneEditor.setParent(child, parent); }

void EditorApp::moveSibling(Entity entity, int step) { _sceneEditor.moveSibling(entity, step); }

void EditorApp::undo() { _sceneEditor.undo(); }

void EditorApp::redo() { _sceneEditor.redo(); }

void EditorApp::saveScene() { _sceneEditor.save(); }

void EditorApp::advanceGame() {
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - _lastFrame).count();
    _lastFrame = now;
    _play.frame(dt);

    const RendererRect rect{0, 0, static_cast<uint32_t>(std::max(0, _viewportBox.x_max - _viewportBox.x_min + 1)),
                            static_cast<uint32_t>(std::max(0, _viewportBox.y_max - _viewportBox.y_min + 1))};
    if (rect.width != _viewportRect.width || rect.height != _viewportRect.height) {
        _viewportRect = rect;
        _rendererLoader.setRect(rect);
    }

    if (rect.width > 0 && rect.height > 0 && _rendererLoader.isLoaded()) {
        DrawBuffer& buffer = _world.singleton<DrawBuffer>();
        buffer.translate(static_cast<float>(rect.width) / 2.0f, static_cast<float>(rect.height) / 2.0f);
        _rendererLoader.beginFrame();
        _rendererLoader.drawBatch(buffer.data(), buffer.size());
        _rendererLoader.endFrame();
    }
}

ftxui::Element EditorApp::renderWindow(PanelId panel, const std::string& title, ftxui::Element content) const {
    const bool focused = _controller->state().focusedPanel == panel;
    const std::string label = focused ? " \xe2\x97\x8f " + title + " " : " " + title + " ";
    auto window = ftxui::window(ftxui::text(label) | ftxui::bold, std::move(content));
    if (focused) {
        window = highlight_border(std::move(window), ftxui::string_width(label), ftxui::Color::Yellow);
    }
    return window | ftxui::flex;
}

ftxui::Element EditorApp::renderEntities() {
    const EditorState& state = _controller->state();
    const std::vector<EntityListEntry> entries = _controller->visibleEntities();
    const bool focused = state.focusedPanel == PanelId::Entities;
    _entityBoxes.rows.assign(entries.size(), ftxui::Box{});

    ftxui::Elements lines;
    for (size_t i = 0; i < entries.size(); ++i) {
        const bool selected = state.selected == entries[i].entity;
        const EntityListEntry& entry = entries[i];
        const char* marker = !entry.hasChildren
                                 ? "  "
                                 : (_controller->entityExpanded(entry.entity) ? "\xe2\x96\xbe " : "\xe2\x96\xb8 ");
        auto line = ftxui::text(std::string(selected ? "> " : "  ") +
                                std::string(static_cast<size_t>(entry.depth) * 2, ' ') + marker + entry.label);
        lines.push_back(mark_cursor(std::move(line), i == state.entityCursor, focused) |
                        ftxui::reflect(_entityBoxes.rows[i]));
    }
    return renderWindow(PanelId::Entities, "Entities", scrollable(std::move(lines))) |
           ftxui::reflect(_entityBoxes.area);
}

ftxui::Element EditorApp::renderViewport() {
    const auto button = [this](const char* label, const char* action, ftxui::Box& box) {
        return ftxui::text("[" + std::string(label) + " " + keyLabel("Global", action) + "]") | ftxui::reflect(box);
    };
    auto header = ftxui::hbox({button("Play", "Play.Start", _playBox), ftxui::text(" "),
                               button("Pause", "Play.Pause", _pauseBox), ftxui::text(" "),
                               button("Stop", "Play.Stop", _stopBox), ftxui::filler(),
                               ftxui::text(stateLabel()) | ftxui::bold});
    const char* frameText = _rendererLoader.frameText();
    auto view = _viewportPanel.render(frameText ? frameText : std::string_view{}) | ftxui::flex |
                ftxui::reflect(_viewportBox);
    return renderWindow(PanelId::Game, "Game", ftxui::vbox({header, ftxui::separator(), view | ftxui::flex})) |
           ftxui::reflect(_viewportBoxes.area);
}

ftxui::Element EditorApp::renderTree(const std::vector<TreeRow>& rows, size_t cursor, bool focused,
                                     PanelBoxes& boxes) {
    boxes.rows.assign(rows.size(), ftxui::Box{});
    ftxui::Elements lines;
    for (size_t i = 0; i < rows.size(); ++i) {
        const TreeRow& row = rows[i];
        const char* marker = !row.hasChildren ? "  " : (row.expanded ? "\xe2\x96\xbe " : "\xe2\x96\xb8 ");
        auto line = style_row(ftxui::text(std::string(static_cast<size_t>(row.depth) * 2, ' ') + marker + row.text),
                              row.style);
        lines.push_back(mark_cursor(std::move(line), i == cursor, focused) | ftxui::reflect(boxes.rows[i]));
    }
    return scrollable(std::move(lines));
}

ftxui::Element EditorApp::renderProperties() {
    const EditorState& state = _controller->state();
    return renderWindow(PanelId::Properties, "Properties",
                        renderTree(_controller->propertyTree(), state.propertiesCursor,
                                   state.focusedPanel == PanelId::Properties, _propertyBoxes)) |
           ftxui::reflect(_propertyBoxes.area);
}

ftxui::Element EditorApp::renderBottom() {
    const EditorState& state = _controller->state();
    const bool focused = state.focusedPanel == PanelId::Bottom;
    const bool console = state.bottomTab == BottomTab::Console;
    const auto tab = [](const char* label, bool active, ftxui::Box& box) {
        auto element = ftxui::text(std::string(" ") + label + " ");
        if (active) element = element | ftxui::inverted;
        return element | ftxui::reflect(box);
    };

    ftxui::Element content;
    if (console) {
        const std::vector<PanelRow> rows = _consolePanel.view().rows;
        const size_t last = rows.empty() ? 0 : rows.size() - 1;
        const size_t cursor = state.consoleFollow ? last : std::min(state.consoleCursor, last);
        _bottomBoxes.rows.clear();
        ftxui::Elements lines;
        for (size_t i = 0; i < rows.size(); ++i) {
            auto line = ftxui::text(rows[i].text);
            if (i == cursor) {
                line = state.consoleFollow ? line | ftxui::focus : mark_cursor(line, true, focused);
            }
            lines.push_back(std::move(line));
        }
        content = scrollable(std::move(lines));
    } else {
        content = renderTree(_controller->projectTree(), state.projectCursor, focused, _bottomBoxes);
    }

    const std::string switchKey = keyLabel(console ? "Console" : "Project", "Tabs.Next");
    auto tabs = ftxui::hbox({tab("Console", console, _consoleTabBox), ftxui::text(" "),
                             tab("Project", !console, _projectTabBox),
                             ftxui::text("   " + switchKey + " switch tab") | ftxui::dim});
    return renderWindow(PanelId::Bottom, "Output", ftxui::vbox({tabs, ftxui::separator(), std::move(content)})) |
           ftxui::reflect(_bottomBoxes.area);
}

std::string EditorApp::keyLabel(std::string_view context, std::string_view action) const {
    const std::vector<KeyChord>* chords = _editorMap.chordsFor(context, action);
    return chords == nullptr || chords->empty() ? "-" : to_string(chords->front());
}

ftxui::Element EditorApp::renderStatusLine() const {
    const EditorState& state = _controller->state();
    const std::string paletteKey = keyLabel("Global", "Palette.Open");
    const CaptureMode capture = state.overlay == Overlay::None ? state.capture : CaptureMode::None;
    if (capture == CaptureMode::Capture) {
        const std::string commandKey = keyLabel("GameCapture", "Game.CommandKey");
        return ftxui::hbox({ftxui::text(" GAME INPUT ") | ftxui::inverted,
                            ftxui::text(" Press " + commandKey + " to use an editor key")});
    }
    if (capture == CaptureMode::Command) {
        return ftxui::hbox({ftxui::text(" EDITOR KEY ") | ftxui::inverted,
                            ftxui::text(" Press one editor key, " + paletteKey + " lists all commands")});
    }
    const std::string unsaved = _sceneEditor.hasUnsavedChanges()
                                    ? "Unsaved changes (" + keyLabel("Global", "Scene.Save") + " to save) "
                                    : "";
    return ftxui::hbox({ftxui::text(" " + paletteKey) | ftxui::bold,
                        ftxui::text("  open the command list (all actions and their keys)") | ftxui::dim,
                        ftxui::filler(), ftxui::text(unsaved) | ftxui::bold});
}

ftxui::Element EditorApp::renderPalette() {
    const EditorState& state = _controller->state();
    const std::vector<PaletteEntry> entries = _controller->paletteEntries();
    ftxui::Elements lines;
    for (size_t i = 0; i < entries.size(); ++i) {
        auto line = ftxui::hbox({ftxui::text(entries[i].context + ": " + entries[i].action), ftxui::filler(),
                                 ftxui::text("  " + entries[i].keys) | ftxui::dim});
        lines.push_back(mark_cursor(std::move(line), i == state.paletteCursor, true));
    }
    if (lines.empty()) lines.push_back(ftxui::text("No matching action") | ftxui::dim);
    const char* title = " Commands ";
    if (state.overlay == Overlay::AddComponent) title = " Add component ";
    if (state.overlay == Overlay::SetParent) title = " Choose a parent ";
    return ftxui::window(ftxui::text(title) | ftxui::bold,
                         ftxui::vbox({ftxui::text(": " + state.paletteQuery + "_"), ftxui::separator(),
                                      scrollable(std::move(lines))})) |
           ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 64) | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 18);
}

ftxui::Element EditorApp::renderOverlay() {
    const EditorState& state = _controller->state();
    if (state.overlay == Overlay::Palette || state.overlay == Overlay::AddComponent ||
        state.overlay == Overlay::SetParent) {
        return renderPalette();
    }
    if (state.overlay == Overlay::Editing) {
        return ftxui::window(ftxui::text(" Editing ") | ftxui::bold, ftxui::text(state.editBuffer + "_")) |
               ftxui::size(ftxui::WIDTH, ftxui::GREATER_THAN, 40);
    }
    const std::string answers = keyLabel("ConfirmQuit", "Quit.Confirm") + " quit    " +
                                keyLabel("ConfirmQuit", "Quit.Cancel") + " cancel";
    const char* question = _sceneEditor.hasUnsavedChanges() ? " Quit and lose the unsaved scene changes? "
                                                            : " Quit the editor? ";
    return ftxui::window(ftxui::text(" Quit ") | ftxui::bold,
                         ftxui::vbox({ftxui::text(question) | ftxui::hcenter,
                                      ftxui::text(" " + answers + " ") | ftxui::hcenter}));
}

ftxui::Component EditorApp::buildLayout() {
    const auto panel = [](std::function<ftxui::Element()> render) { return ftxui::Renderer(std::move(render)); };
    auto entityList = panel([this] { return renderEntities(); });
    auto viewport = panel([this] { return renderViewport(); });
    auto properties = panel([this] { return renderProperties(); });
    auto bottom = panel([this] { return renderBottom(); });

    auto split = [](ftxui::Component main, ftxui::Component back, ftxui::Direction direction, int* size) {
        return ftxui::ResizableSplit({
            .main = std::move(main),
            .back = std::move(back),
            .direction = direction,
            .main_size = size,
            .separator_func = [] { return ftxui::separatorCharacter(" "); },
        });
    };

    PaneSizes& panes = _controller->paneSizes();
    auto centerRight = split(properties, viewport, ftxui::Direction::Right, &panes.right);
    auto top = split(entityList, centerRight, ftxui::Direction::Left, &panes.left);
    auto layout = split(bottom, top, ftxui::Direction::Down, &panes.bottom);

    return ftxui::Renderer(layout, [this, layout] {
        advanceGame();
        _controller->sync();
        auto screen = ftxui::vbox({layout->Render() | ftxui::flex, renderStatusLine()});
        if (_controller->state().overlay == Overlay::None) return screen;
        return ftxui::dbox({screen, renderOverlay() | ftxui::clear_under | ftxui::center});
    });
}

bool EditorApp::handleClick(int x, int y) {
    if (_playBox.Contain(x, y)) play();
    else if (_pauseBox.Contain(x, y)) togglePause();
    else if (_stopBox.Contain(x, y)) stop();
    else if (_consoleTabBox.Contain(x, y) || _projectTabBox.Contain(x, y)) {
        _controller->focusPanel(PanelId::Bottom);
        _controller->selectTab(_consoleTabBox.Contain(x, y) ? BottomTab::Console : BottomTab::Project);
    } else {
        const std::pair<PanelId, const PanelBoxes*> panels[] = {{PanelId::Entities, &_entityBoxes},
                                                               {PanelId::Game, &_viewportBoxes},
                                                               {PanelId::Properties, &_propertyBoxes},
                                                               {PanelId::Bottom, &_bottomBoxes}};
        for (const auto& [id, boxes] : panels) {
            if (!boxes->area.Contain(x, y)) continue;
            if (const std::optional<size_t> row = row_at(boxes->rows, x, y)) {
                _controller->clickRow(id, *row);
            } else {
                _controller->focusPanel(id);
            }
        }
    }
    _controller->sync();
    return false;
}

bool EditorApp::handleMouse(const ftxui::Mouse& mouse) {
    if (mouse.button == ftxui::Mouse::WheelUp || mouse.button == ftxui::Mouse::WheelDown) {
        const int delta = mouse.button == ftxui::Mouse::WheelUp ? -1 : 1;
        if (_entityBoxes.area.Contain(mouse.x, mouse.y)) _controller->scrollPanel(PanelId::Entities, delta);
        if (_propertyBoxes.area.Contain(mouse.x, mouse.y)) _controller->scrollPanel(PanelId::Properties, delta);
        if (_bottomBoxes.area.Contain(mouse.x, mouse.y)) _controller->scrollPanel(PanelId::Bottom, delta);
        return true;
    }
    if (mouse.button != ftxui::Mouse::Left) return false;
    const bool pressed = mouse.motion == ftxui::Mouse::Pressed;
    const bool startsClick = pressed && !_mouseDown;
    _mouseDown = mouse.motion != ftxui::Mouse::Released;
    if (!startsClick || _controller->state().overlay != Overlay::None) return false;
    return handleClick(mouse.x, mouse.y);
}

bool EditorApp::handleEvent(ftxui::Event event) {
    if (event == ftxui::Event::Custom) {
        onBuildPoll();
        _controller->sync();
        return false;
    }
    if (event.is_mouse()) return handleMouse(event.mouse());
    const std::optional<KeyChord> chord = key_chord_from_event(event);
    if (!chord) return false;
    _controller->handleKey(with_shift_state(*chord, shift_key_held()));
    return true;
}

void EditorApp::run() {
    auto layout = buildLayout();
    layout |= ftxui::CatchEvent([this](ftxui::Event event) { return handleEvent(std::move(event)); });

    auto screen = ftxui::ScreenInteractive::Fullscreen();
    screen.ForceHandleCtrlC(false);
    screen.ForceHandleCtrlZ(false);
    _screen = &screen;

    std::atomic<bool> running{true};
    std::thread ticker([&] {
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
            if (_animating || _building) screen.PostEvent(ftxui::Event::Custom);
        }
    });
    screen.Post([] { deliver_ctrl_c_as_key(); });
    screen.Loop(layout);
    running = false;
    ticker.join();
    _screen = nullptr;
    _launcher.cancel();
    _play.stop();
}

} // namespace gw::editor
