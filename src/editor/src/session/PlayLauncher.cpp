#include "gw/editor/session/PlayLauncher.hpp"
#include <chrono>
#include <exception>
#include <utility>

namespace gw::editor::session {

PlayLauncher::PlayLauncher(PlayController& play, BuildFn build) : _play(play), _build(std::move(build)) {}

LaunchStatus PlayLauncher::requestPlay() {
    if (_play.state() != GameLoop::State::Stopped) return launch();

    if (_pending.valid()) {
        if (!_cancelled) return LaunchStatus::Building;
        if (!finished()) {
            _cancelled = false;
            return LaunchStatus::Building;
        }
        _pending = {};
    }

    _cancelled = false;
    _lastError.clear();
    if (!_build) return launch();
    _pending = std::async(std::launch::async, _build);
    return LaunchStatus::Building;
}

LaunchStatus PlayLauncher::poll() {
    if (!_pending.valid()) return LaunchStatus::Idle;
    if (!finished()) return _cancelled ? LaunchStatus::Idle : LaunchStatus::Building;

    BuildResult result;
    try {
        result = _pending.get();
    } catch (const std::exception& e) {
        result.ok = false;
        result.error = std::string("game build failed: ") + e.what();
    }

    if (_cancelled) {
        _cancelled = false;
        return LaunchStatus::Idle;
    }
    if (!result.ok) {
        _lastError = result.error;
        return LaunchStatus::Failed;
    }
    return launch();
}

bool PlayLauncher::cancel() {
    if (!building()) return false;
    _cancelled = true;
    return true;
}

bool PlayLauncher::finished() const {
    return _pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

LaunchStatus PlayLauncher::launch() {
    if (_play.play()) return LaunchStatus::Playing;
    _lastError = _play.lastError();
    return LaunchStatus::Failed;
}

} // namespace gw::editor::session
