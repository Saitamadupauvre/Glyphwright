#include "gw/input/InputContextStack.hpp"

namespace gw {

void InputContextStack::push(std::string name, bool blocking) {
    _contexts.push_back(InputContext{std::move(name), blocking});
}

bool InputContextStack::pop() {
    if (_contexts.empty()) return false;
    _contexts.pop_back();
    return true;
}

void InputContextStack::clear() { _contexts.clear(); }

const InputContext* InputContextStack::top() const { return _contexts.empty() ? nullptr : &_contexts.back(); }

std::vector<std::string_view> InputContextStack::activeContexts() const {
    std::vector<std::string_view> active;
    for (auto it = _contexts.rbegin(); it != _contexts.rend(); ++it) {
        active.push_back(it->name);
        if (it->blocking) break;
    }
    return active;
}

std::optional<ResolvedAction> InputContextStack::resolve(const InputActionMap& map, const KeyChord& chord) const {
    for (const std::string_view context : activeContexts()) {
        if (const std::string* action = map.actionFor(context, chord)) {
            return ResolvedAction{std::string(context), *action};
        }
    }
    return std::nullopt;
}

} // namespace gw
