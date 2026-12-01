#include "gw/editor/commands/CommandStack.hpp"

namespace gw::editor {

CommandReport CommandStack::execute(std::unique_ptr<Command> command) {
    CommandResult result = command->execute(_world);
    CommandReport report{std::move(result), command->description()};
    if (report.result.ok && report.result.changed) {
        _redo.clear();
        _undo.push_back(Entry{std::move(command), ++_lastRevision});
    }
    return report;
}

CommandReport CommandStack::undo() {
    if (_undo.empty()) return {CommandResult::failure("nothing to undo"), {}};

    Entry entry = std::move(_undo.back());
    _undo.pop_back();
    CommandResult result = entry.command->undo(_world);
    CommandReport report{std::move(result), entry.command->description()};
    if (report.result.ok) {
        _redo.push_back(std::move(entry));
    } else {
        _saved.reset();
    }
    return report;
}

CommandReport CommandStack::redo() {
    if (_redo.empty()) return {CommandResult::failure("nothing to redo"), {}};

    Entry entry = std::move(_redo.back());
    _redo.pop_back();
    CommandResult result = entry.command->execute(_world);
    CommandReport report{std::move(result), entry.command->description()};
    if (report.result.ok) {
        _undo.push_back(std::move(entry));
    } else {
        _redo.clear();
    }
    return report;
}

} // namespace gw::editor
