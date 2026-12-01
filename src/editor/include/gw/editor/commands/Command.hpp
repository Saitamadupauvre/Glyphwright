#pragma once
#include <string>
#include <utility>
#include "gw/World.hpp"

namespace gw::editor {

struct CommandResult {
    bool ok = true;
    bool changed = true;
    std::string error;

    static CommandResult success() { return {}; }
    static CommandResult unchanged() { return {true, false, {}}; }
    static CommandResult failure(std::string message) { return {false, false, std::move(message)}; }
};

class Command {
public:
    virtual ~Command() = default;

    virtual CommandResult execute(World& world) = 0;
    virtual CommandResult undo(World& world) = 0;
    virtual std::string description() const = 0;
};

} // namespace gw::editor
