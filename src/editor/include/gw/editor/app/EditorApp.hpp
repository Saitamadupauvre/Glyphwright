#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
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
#include "gw/editor/state/EditorController.hpp"
#include "gw/editor/state/EditorHost.hpp"
#include "gw/editor/state/SceneEditor.hpp"

namespace gw::editor {

class EditorApp : private EditorHost {
public:
    EditorApp(World& world, const ReflectionRegistry& registry, session::PlayController& playController,
              std::vector<KnownType> knownTypes, std::filesystem::path projectRoot,
              std::vector<KnownType> knownSingletonTypes = {},
              std::filesystem::path rendererLibraryPath = {}, session::PlayLauncher::BuildFn gameBuild = {},
              std::filesystem::path scenePath = {});

    void run();

private:
    struct PanelBoxes {
        ftxui::Box area;
        std::vector<ftxui::Box> rows;
    };

    const std::vector<EntityListEntry>& entities() override;
    std::vector<PanelRow> propertyRows(std::optional<Entity> selected) override;
    std::vector<PanelRow> projectRows() override;
    size_t consoleLineCount() override;
    GameLoop::State playState() override;
    void play() override;
    void togglePause() override;
    void stop() override;
    void quit() override;
    void pressGameAction(std::string_view action) override;
    void commitEdit(const std::string& text) override;
    std::optional<std::string> beginFieldEdit(Entity entity, const RowTarget& target) override;
    std::vector<std::string> addableComponents(Entity entity) override;
    void addComponent(Entity entity, const std::string& name) override;
    void removeComponent(Entity entity, const std::string& name) override;
    std::optional<Entity> createEntity() override;
    void destroyEntity(Entity entity) override;
    std::optional<Entity> createChildEntity(Entity parent) override;
    std::vector<ParentChoice> parentChoices(Entity entity) override;
    void setParent(Entity child, Entity parent) override;
    void moveSibling(Entity entity, int step) override;
    void undo() override;
    void redo() override;
    void saveScene() override;

    ftxui::Component buildLayout();
    void advanceGame();
    bool handleEvent(ftxui::Event event);
    bool handleMouse(const ftxui::Mouse& mouse);
    bool handleClick(int x, int y);

    ftxui::Element renderEntities();
    ftxui::Element renderViewport();
    ftxui::Element renderProperties();
    ftxui::Element renderBottom();
    ftxui::Element renderStatusLine() const;
    ftxui::Element renderOverlay();
    ftxui::Element renderPalette();
    ftxui::Element renderTree(const std::vector<TreeRow>& rows, size_t cursor, bool focused, PanelBoxes& boxes);
    ftxui::Element renderWindow(PanelId panel, const std::string& title, ftxui::Element content) const;
    std::string keyLabel(std::string_view context, std::string_view action) const;

    void onBuildPoll();
    void reportLaunch(session::LaunchStatus status);
    void logError(const std::string& message);
    void logAll(const std::vector<std::string>& errors);
    InputActionMap loadEditorMap(const std::filesystem::path& projectRoot);
    void reloadGameMap();
    const char* stateLabel() const;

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
    SceneEditor _sceneEditor;
    std::vector<PanelRow> _projectRows;
    std::chrono::steady_clock::time_point _projectRowsTime{};

    PanelBoxes _entityBoxes;
    PanelBoxes _viewportBoxes;
    PanelBoxes _propertyBoxes;
    PanelBoxes _bottomBoxes;
    ftxui::Box _playBox;
    ftxui::Box _pauseBox;
    ftxui::Box _stopBox;
    ftxui::Box _consoleTabBox;
    ftxui::Box _projectTabBox;
    bool _mouseDown = false;
    ftxui::ScreenInteractive* _screen = nullptr;

    InputActionMap _editorMap;
    std::unique_ptr<EditorController> _controller;
};

} // namespace gw::editor
