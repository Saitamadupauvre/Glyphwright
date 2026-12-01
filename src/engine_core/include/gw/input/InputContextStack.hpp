#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "gw/input/InputActionMap.hpp"

namespace gw {

struct InputContext {
    std::string name;
    bool blocking = false;
};

struct ResolvedAction {
    std::string context;
    std::string action;
};

class InputContextStack {
public:
    void push(std::string name, bool blocking = false);
    bool pop();
    void clear();

    bool empty() const { return _contexts.empty(); }
    size_t size() const { return _contexts.size(); }
    const InputContext* top() const;

    std::vector<std::string_view> activeContexts() const;

    std::optional<ResolvedAction> resolve(const InputActionMap& map, const KeyChord& chord) const;

private:
    std::vector<InputContext> _contexts;
};

} // namespace gw
