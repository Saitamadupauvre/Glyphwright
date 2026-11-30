#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <vector>
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/box.hpp>
#include "gw/Reflection.hpp"
#include "gw/RendererLoader.hpp"
#include "gw/Transform.hpp"
#include "gw/World.hpp"
#include "gw/editor/panels/ConsolePanel.hpp"
#include "gw/editor/panels/EntityListPanel.hpp"
#include "gw/editor/panels/FolderPanel.hpp"
#include "gw/editor/panels/PropertiesPanel.hpp"
#include "gw/editor/panels/ViewportPanel.hpp"
#include "gw/editor/session/PlayController.hpp"
#include "gw/editor/session/PlayLauncher.hpp"

namespace gw::editor {

class EditorApp {
public:
    EditorApp(World& world, const ReflectionRegistry& registry, session::PlayController& playController,
              std::vector<KnownType> knownTypes, std::filesystem::path projectRoot,
              std::vector<KnownType> knownSingletonTypes = {},
              std::filesystem::path rendererLibraryPath = {}, session::PlayLauncher::BuildFn gameBuild = {});

    void run();

private:
    ftxui::Component buildEntityListComponent();
    ftxui::Component buildViewportComponent();
    ftxui::Component buildPropertiesComponent();
    ftxui::Component buildBottomComponent();
    void onPlay();
    void onPause();
    void onStop();
    void onBuildPoll();
    void reportLaunch(session::LaunchStatus status);
    void logError(const std::string& message);
    const char* stateLabel() const;
    ftxui::Element renderPanel(const PanelView& view) const;
    ftxui::Element renderRows(const std::vector<PanelRow>& rows) const;

    World& _world;
    session::PlayController& _play;
    session::PlayLauncher _launcher;
    std::atomic<bool> _building{false};
    std::atomic<bool> _animating{false};
    std::chrono::steady_clock::time_point _lastFrame = std::chrono::steady_clock::now();
    EntityListPanel _entityListPanel;
    ViewportPanel _viewportPanel;
    RendererLoader _rendererLoader;
    ftxui::Box _viewportBox;
    gw::RendererRect _viewportRect{};
    PropertiesPanel _propertiesPanel;
    ConsolePanel _consolePanel;
    FolderPanel _folderPanel;

    std::vector<std::string> _entityLabels;
    std::vector<std::string> _bottomTabLabels{"Console", "Project"};
    int _selectedEntityIndex = 0;
    int _selectedBottomTab = 0;
    int _leftPaneWidth = 30;
    int _rightPaneWidth = 40;
    int _bottomPaneHeight = 12;
};

} // namespace gw::editor
