#include "gw/GameLoop.hpp"
#include "gw/World.hpp"
#include "gw/input/InputState.hpp"

namespace gw {

GameLoop::GameLoop(World& world, SystemRegistry& registry, float fixedDt, float maxFrameTime)
    : _world(&world), _registry(&registry), _fixedDt(fixedDt), _maxFrameTime(maxFrameTime) {}

void GameLoop::play() {
    if (_state != State::Stopped) return;

    _initSystems = _registry->resolveOrder(Phase::Init);
    _fixedUpdateSystems = _registry->resolveOrder(Phase::FixedUpdate);
    _updateSystems = _registry->resolveOrder(Phase::Update);
    _renderSystems = _registry->resolveOrder(Phase::Render);

    _accumulator = 0.0f;
    _state = State::Playing;
    runPhase(_initSystems);
}

void GameLoop::stop() {
    _state = State::Stopped;
    _accumulator = 0.0f;
    _initSystems.clear();
    _fixedUpdateSystems.clear();
    _updateSystems.clear();
    _renderSystems.clear();
}

void GameLoop::pause() {
    if (_state == State::Playing) _state = State::Paused;
}

void GameLoop::resume() {
    if (_state == State::Paused) _state = State::Playing;
}

void GameLoop::tick(float dt) {
    if (_state != State::Playing) return;

    if (dt > _maxFrameTime) dt = _maxFrameTime;
    if (dt < 0.0f) dt = 0.0f;

    _accumulator += dt;
    if (_fixedDt > 0.0f) {
        while (_accumulator >= _fixedDt) {
            if (InputState* input = inputState()) input->beginFixedStep();
            runPhase(_fixedUpdateSystems);
            if (InputState* input = inputState()) input->endPhase();
            _accumulator -= _fixedDt;
        }
    }

    if (InputState* input = inputState()) input->beginUpdate();
    runPhase(_updateSystems);
    if (InputState* input = inputState()) input->endPhase();
    runPhase(_renderSystems);
}

void GameLoop::renderFrame() {
    runPhase(_registry->resolveOrder(Phase::Render));
}

InputState* GameLoop::inputState() {
    return _world->hasSingleton<InputState>() ? &_world->singleton<InputState>() : nullptr;
}

void GameLoop::runPhase(const std::vector<SystemInfo>& systems) {
    for (const auto& system : systems) {
        system.fn(*_world);
    }
}

} // namespace gw
