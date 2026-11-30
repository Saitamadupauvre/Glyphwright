#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "gw/input/KeyChord.hpp"

namespace gw {

struct InputBinding {
    std::string action;
    std::vector<KeyChord> chords;
};

struct InputContextBindings {
    std::string context;
    std::vector<InputBinding> bindings;
};

struct InputMapResult {
    bool ok = true;
    std::vector<std::string> errors;
};

class InputActionMap {
public:
    InputMapResult loadJson(std::string_view json);

    InputMapResult applyOverridesJson(std::string_view json);

    std::string toJson() const;

    InputMapResult bind(std::string_view context, std::string_view action, std::vector<KeyChord> chords);

    const std::string* actionFor(std::string_view context, const KeyChord& chord) const;

    const std::vector<KeyChord>* chordsFor(std::string_view context, std::string_view action) const;

    const InputContextBindings* findContext(std::string_view context) const;

    const std::vector<InputContextBindings>& contexts() const { return _contexts; }

private:
    InputBinding& bindingFor(std::string_view context, std::string_view action);

    std::vector<InputContextBindings> _contexts;
};

} // namespace gw
