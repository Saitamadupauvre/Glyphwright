#include "gw/editor/app/EditorApp.hpp"
#include <algorithm>
#include <string_view>
#include <thread>
#include <ftxui/component/screen_interactive.hpp>
#include "gw/DrawBuffer.hpp"

namespace gw::editor {

namespace {

ftxui::Element decorate(const PanelRow& row) {
    auto element = ftxui::text(std::string(row.depth * 2, ' ') + row.text);
    switch (row.style) {
        case RowStyle::Bold: return element | ftxui::bold;
        case RowStyle::Dim: return element | ftxui::dim;
        case RowStyle::Normal: return element;
    }
    return element;
}

} // namespace

EditorApp::EditorApp(World& world, const ReflectionRegistry& registry, session::PlayController& playController,
                      std::vector<KnownType> knownTypes, std::filesystem::path projectRoot,
                      std::vector<KnownType> knownSingletonTypes,
                      std::filesystem::path rendererLibraryPath, session::PlayLauncher::BuildFn gameBuild)
    : _world(world),
      _play(playController),
      _launcher(playController, std::move(gameBuild)),
      _entityListPanel(world),
      _propertiesPanel(world, registry, std::move(knownTypes), std::move(knownSingletonTypes)),
      _folderPanel(std::move(projectRoot)) {
    if (!rendererLibraryPath.empty()) {
        if (!_rendererLoader.load(rendererLibraryPath, _viewportRect)) {
            _consolePanel.log("Error: cannot load renderer '" + rendererLibraryPath.string() + "'");
        }
    } else {
        _consolePanel.log("No renderer loaded: pass --renderer <path> to see the scene in the viewport.");
    }
}

const char* EditorApp::stateLabel() const {
    if (_launcher.building()) return "Building...";
    switch (_play.state()) {
        case GameLoop::State::Playing: return "Playing";
        case GameLoop::State::Paused: return "Paused";
        case GameLoop::State::Stopped: break;
    }
    return "Stopped";
}

void EditorApp::onPlay() {
    if (_launcher.building()) return;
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

void EditorApp::onPause() {
    if (_play.state() == GameLoop::State::Playing) {
        _play.pause();
        _animating = false;
        _consolePanel.log("Pause");
    } else if (_play.state() == GameLoop::State::Paused) {
        _play.resume();
        _animating = true;
        _consolePanel.log("Resume");
    }
}

void EditorApp::onStop() {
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

ftxui::Element EditorApp::renderRows(const std::vector<PanelRow>& rows) const {
    ftxui::Elements lines;
    for (const auto& row : rows) {
        lines.push_back(decorate(row));
        if (!row.children.empty()) lines.push_back(renderRows(row.children));
    }
    return ftxui::vbox(std::move(lines));
}

ftxui::Element EditorApp::renderPanel(const PanelView& view) const {
    return ftxui::window(ftxui::text(" " + view.title + " ") | ftxui::bold,
                         renderRows(view.rows) | ftxui::vscroll_indicator | ftxui::frame | ftxui::flex);
}

ftxui::Component EditorApp::buildEntityListComponent() {
    _entityLabels.clear();
    for (const auto& row : _entityListPanel.view().rows) _entityLabels.push_back(row.text);
    auto menu = ftxui::Menu(&_entityLabels, &_selectedEntityIndex);
    return ftxui::Renderer(menu, [this, menu] {
        _entityLabels.clear();
        for (const auto& row : _entityListPanel.view().rows) _entityLabels.push_back(row.text);
        const int count = static_cast<int>(_entityLabels.size());
        if (_selectedEntityIndex >= count) _selectedEntityIndex = count > 0 ? count - 1 : 0;
        return ftxui::window(ftxui::text(" " + _entityListPanel.view().title + " ") | ftxui::bold,
                             menu->Render() | ftxui::vscroll_indicator | ftxui::frame | ftxui::flex);
    });
}

ftxui::Component EditorApp::buildViewportComponent() {
    auto play = ftxui::Button("Play (p)", [this] { onPlay(); }, ftxui::ButtonOption::Ascii());
    auto pause = ftxui::Button("Pause (o)", [this] { onPause(); }, ftxui::ButtonOption::Ascii());
    auto stop = ftxui::Button("Stop (s)", [this] { onStop(); }, ftxui::ButtonOption::Ascii());
    auto toolbar = ftxui::Container::Horizontal({play, pause, stop});

    auto view = ftxui::Renderer([this] {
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

        const char* frameText = _rendererLoader.frameText();
        return _viewportPanel.render(frameText ? frameText : std::string_view{}) | ftxui::flex |
               ftxui::reflect(_viewportBox);
    });

    auto container = ftxui::Container::Vertical({toolbar, view});
    return ftxui::Renderer(container, [this, play, pause, stop, view] {
        auto header = ftxui::hbox({play->Render(), ftxui::text(" "), pause->Render(), ftxui::text(" "),
                                   stop->Render(), ftxui::filler(), ftxui::text(stateLabel()) | ftxui::bold});
        return ftxui::window(ftxui::text(" Game ") | ftxui::bold,
                             ftxui::vbox({header, ftxui::separator(), view->Render() | ftxui::flex})) |
               ftxui::flex;
    });
}

ftxui::Component EditorApp::buildPropertiesComponent() {
    return ftxui::Renderer([this] {
        std::optional<Entity> selected;
        if (_selectedEntityIndex >= 0 &&
            static_cast<std::size_t>(_selectedEntityIndex) < _entityListPanel.entityCount()) {
            selected = _entityListPanel.entityAt(_selectedEntityIndex);
        }
        return renderPanel(_propertiesPanel.view(selected));
    });
}

ftxui::Component EditorApp::buildBottomComponent() {
    auto tabs = ftxui::Toggle(&_bottomTabLabels, &_selectedBottomTab);

    auto console = ftxui::Renderer([this] {
        return renderRows(_consolePanel.view().rows) | ftxui::focusPositionRelative(0.0f, 1.0f);
    });
    auto project = ftxui::Renderer([this] { return renderRows(_folderPanel.view().rows); });
    auto content = ftxui::Container::Tab({console, project}, &_selectedBottomTab);

    auto container = ftxui::Container::Vertical({tabs, content});
    return ftxui::Renderer(container, [tabs, content] {
        return ftxui::vbox({
                   tabs->Render(),
                   ftxui::separator(),
                   content->Render() | ftxui::vscroll_indicator | ftxui::frame | ftxui::flex,
               }) |
               ftxui::border;
    });
}

void EditorApp::run() {
    auto entityList = buildEntityListComponent();
    auto viewport = buildViewportComponent();
    auto properties = buildPropertiesComponent();
    auto bottom = buildBottomComponent();

    auto split = [](ftxui::Component main, ftxui::Component back, ftxui::Direction direction, int* size) {
        return ftxui::ResizableSplit({
            .main = std::move(main),
            .back = std::move(back),
            .direction = direction,
            .main_size = size,
            .separator_func = [] { return ftxui::separatorCharacter(" "); },
        });
    };

    auto centerRight = split(properties, viewport, ftxui::Direction::Right, &_rightPaneWidth);
    auto top = split(entityList, centerRight, ftxui::Direction::Left, &_leftPaneWidth);
    auto layout = split(bottom, top, ftxui::Direction::Down, &_bottomPaneHeight);

    auto screen = ftxui::ScreenInteractive::Fullscreen();
    layout |= ftxui::CatchEvent([this](ftxui::Event event) {
        if (event == ftxui::Event::Custom) {
            onBuildPoll();
            return false;
        }
        if (event == ftxui::Event::Character('p')) { onPlay(); return true; }
        if (event == ftxui::Event::Character('o')) { onPause(); return true; }
        if (event == ftxui::Event::Character('s')) { onStop(); return true; }
        return false;
    });

    std::atomic<bool> running{true};
    std::thread ticker([&] {
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
            if (_animating || _building) screen.PostEvent(ftxui::Event::Custom);
        }
    });
    screen.Loop(layout);
    running = false;
    ticker.join();
    _launcher.cancel();
    _play.stop();
}

} // namespace gw::editor
