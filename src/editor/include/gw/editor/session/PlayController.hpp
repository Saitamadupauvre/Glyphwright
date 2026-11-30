#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>
#include "gw/DLLoader.hpp"
#include "gw/GameLoop.hpp"
#include "gw/GameModule.hpp"
#include "gw/Reflection.hpp"
#include "gw/System.hpp"
#include "gw/World.hpp"
#include "gw/scene/SceneTypes.hpp"

namespace gw::editor::session {

class PlayController {
public:
    PlayController(World& world, SystemRegistry& systems, ReflectionRegistry& reflection,
                   std::vector<SceneComponentBinding> bindings, std::filesystem::path gameModulePath);
    ~PlayController();

    PlayController(const PlayController&) = delete;
    PlayController& operator=(const PlayController&) = delete;

    bool play();
    void pause();
    void resume();
    void stop();

    void frame(float dt);

    GameLoop::State state() const { return _loop.state(); }
    bool isPlaying() const { return _loop.state() == GameLoop::State::Playing; }
    const std::string& lastError() const { return _lastError; }
    const std::filesystem::path& gameModulePath() const { return _gameModulePath; }

private:
    bool loadModule();
    void unloadModule();
    bool restoreScene();

    World& _world;
    SystemRegistry& _systems;
    ReflectionRegistry& _reflection;
    std::vector<SceneComponentBinding> _bindings;
    std::filesystem::path _gameModulePath;
    GameLoop _loop;
    DLLoader<GameModuleAbiFn> _module;
    std::filesystem::path _moduleCopy;
    std::string _snapshot;
    std::string _lastError;
    size_t _systemMark = 0;
    size_t _reflectionMark = 0;
    bool _active = false;
};

} // namespace gw::editor::session
