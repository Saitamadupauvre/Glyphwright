#include "gw/editor/session/PlayController.hpp"
#include <atomic>
#include <chrono>
#include <exception>
#include "gw/scene/SceneJson.hpp"

namespace gw::editor::session {

namespace fs = std::filesystem;

PlayController::PlayController(World& world, SystemRegistry& systems, ReflectionRegistry& reflection,
                               std::vector<SceneComponentBinding> bindings, fs::path gameModulePath)
    : _world(world),
      _systems(systems),
      _reflection(reflection),
      _bindings(std::move(bindings)),
      _gameModulePath(std::move(gameModulePath)),
      _loop(world, systems) {}

PlayController::~PlayController() { stop(); }

bool PlayController::play() {
    if (_loop.state() == GameLoop::State::Paused) {
        _loop.resume();
        return true;
    }
    if (_loop.state() == GameLoop::State::Playing) return true;

    _lastError.clear();
    _snapshot = serialize_scene_json(_world, _reflection, _bindings);
    if (!loadModule()) return false;

    try {
        _loop.play();
    } catch (const std::exception& e) {
        _lastError = std::string("cannot start the game loop: ") + e.what();
        _loop.stop();
        unloadModule();
        return false;
    }
    _active = true;
    return true;
}

void PlayController::pause() { _loop.pause(); }

void PlayController::resume() { _loop.resume(); }

void PlayController::stop() {
    if (!_active) return;
    _loop.stop();
    if (!restoreScene()) _world.clear();
    unloadModule();
    _active = false;
}

void PlayController::frame(float dt) {
    _loop.tick(dt);
    if (_loop.state() != GameLoop::State::Playing) _loop.renderFrame();
}

bool PlayController::loadModule() {
    if (_gameModulePath.empty()) return true;

    std::error_code ec;
    if (!fs::is_regular_file(_gameModulePath, ec)) {
        _lastError = "game module not found: '" + _gameModulePath.string() + "' (build the project first)";
        return false;
    }

    static std::atomic<unsigned> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    _moduleCopy = fs::temp_directory_path(ec) /
                  ("gw_play_" + std::to_string(stamp) + "_" + std::to_string(counter++) + "_" +
                   _gameModulePath.filename().string());
    fs::copy_file(_gameModulePath, _moduleCopy, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        _lastError = "cannot copy game module '" + _gameModulePath.string() + "': " + ec.message();
        _moduleCopy.clear();
        return false;
    }

    _systemMark = _systems.size();
    _reflectionMark = _reflection.all().size();

    if (!_module.open(_moduleCopy, kGameModuleEntrySymbol)) {
        _lastError = "cannot load game module '" + _gameModulePath.string() + "'";
        unloadModule();
        return false;
    }
    if (_module.entryPoint()() != kGameModuleAbiVersion) {
        _lastError = "game module '" + _gameModulePath.string() + "' was built for another engine version";
        unloadModule();
        return false;
    }
    return true;
}

void PlayController::unloadModule() {
    if (_moduleCopy.empty()) return;
    _systems.truncate(_systemMark);
    _reflection.truncate(_reflectionMark);
    _module.close();
    std::error_code ec;
    fs::remove(_moduleCopy, ec);
    _moduleCopy.clear();
}

bool PlayController::restoreScene() {
    _world.clear();
    SceneDeserializeResult result =
        deserialize_scene_json(_world, _reflection, _bindings, _snapshot, SceneHandles::Preserve);
    if (!result.ok) {
        _lastError = "cannot restore the scene after Stop";
        for (const std::string& error : result.errors) _lastError += "\n  " + error;
        return false;
    }
    return true;
}

} // namespace gw::editor::session
