#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "gw/World.hpp"
#include "gw/editor/commands/Command.hpp"

namespace gw::editor {

struct CommandReport {
    CommandResult result;
    std::string description;
};

class CommandStack {
public:
    explicit CommandStack(World& world) : _world(world) {}

    CommandReport execute(std::unique_ptr<Command> command);
    CommandReport undo();
    CommandReport redo();

    size_t undoCount() const { return _undo.size(); }
    size_t redoCount() const { return _redo.size(); }

    bool dirty() const { return _saved != currentRevision(); }
    void markSaved() { _saved = currentRevision(); }

private:
    struct Entry {
        std::unique_ptr<Command> command;
        uint64_t revision;
    };

    uint64_t currentRevision() const { return _undo.empty() ? 0 : _undo.back().revision; }

    World& _world;
    std::vector<Entry> _undo;
    std::vector<Entry> _redo;
    uint64_t _lastRevision = 0;
    std::optional<uint64_t> _saved = 0;
};

} // namespace gw::editor
