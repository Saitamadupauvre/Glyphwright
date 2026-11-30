#pragma once
#include <functional>
#include <future>
#include <string>
#include "gw/editor/session/GameBuilder.hpp"
#include "gw/editor/session/PlayController.hpp"

namespace gw::editor::session {

enum class LaunchStatus { Idle, Building, Playing, Failed };

class PlayLauncher {
public:
    using BuildFn = std::function<BuildResult()>;

    PlayLauncher(PlayController& play, BuildFn build);

    LaunchStatus requestPlay();
    LaunchStatus poll();
    bool cancel();

    bool building() const { return _pending.valid() && !_cancelled; }
    bool busy() const { return _pending.valid(); }
    const std::string& lastError() const { return _lastError; }

private:
    bool finished() const;
    LaunchStatus launch();

    PlayController& _play;
    BuildFn _build;
    std::future<BuildResult> _pending;
    std::string _lastError;
    bool _cancelled = false;
};

} // namespace gw::editor::session
