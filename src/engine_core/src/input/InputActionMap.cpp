#include "gw/input/InputActionMap.hpp"
#include <algorithm>
#include <utility>
#include "gw/scene/JsonValue.hpp"

namespace gw {

namespace {

void report(InputMapResult& result, std::string message) {
    result.ok = false;
    result.errors.push_back(std::move(message));
}

void parse_chords(const std::string& where, const detail::JsonArray& chords, InputBinding& binding,
                  InputMapResult& result) {
    for (const detail::JsonValue& chordValue : chords) {
        const std::string* text = detail::asString(chordValue);
        if (text == nullptr) {
            report(result, where + " has a key chord that is not a string");
            continue;
        }
        const std::optional<KeyChord> chord = parse_key_chord(*text);
        if (!chord) {
            report(result, where + " has an unknown key chord '" + *text + "'");
            continue;
        }
        binding.chords.push_back(*chord);
    }
}

void parse_actions(const detail::JsonObject& actions, InputContextBindings& context, InputMapResult& result) {
    for (const auto& [actionName, chordsValue] : actions) {
        const std::string where = "'" + context.context + "' / '" + actionName + "'";
        const detail::JsonArray* chords = detail::asArray(chordsValue);
        if (actionName.empty() || chords == nullptr) {
            report(result, where + " must be a named array of key chords");
            continue;
        }
        const bool repeated = std::any_of(context.bindings.begin(), context.bindings.end(),
                                          [&](const InputBinding& b) { return b.action == actionName; });
        if (repeated) {
            report(result, where + " is declared twice");
            continue;
        }
        InputBinding binding{actionName, {}};
        parse_chords(where, *chords, binding, result);
        context.bindings.push_back(std::move(binding));
    }
}

InputMapResult parse_contexts(std::string_view json, std::vector<InputContextBindings>& out) {
    InputMapResult result;

    detail::JsonValue document;
    if (!detail::parseJson(json, document)) {
        report(result, "input map is not valid JSON");
        return result;
    }
    const detail::JsonObject* root = detail::asObject(document);
    const detail::JsonValue* contextsValue = root ? detail::findMember(*root, "contexts") : nullptr;
    const detail::JsonObject* contexts = contextsValue ? detail::asObject(*contextsValue) : nullptr;
    if (contexts == nullptr) {
        report(result, "input map needs a \"contexts\" object");
        return result;
    }

    for (const auto& [contextName, actionsValue] : *contexts) {
        const detail::JsonObject* actions = detail::asObject(actionsValue);
        if (actions == nullptr) {
            report(result, "context '" + contextName + "' must be an object");
            continue;
        }
        const bool repeated = std::any_of(out.begin(), out.end(), [&](const InputContextBindings& c) {
            return c.context == contextName;
        });
        if (repeated) {
            report(result, "context '" + contextName + "' is declared twice");
            continue;
        }
        InputContextBindings context{contextName, {}};
        parse_actions(*actions, context, result);
        out.push_back(std::move(context));
    }
    return result;
}

void check_duplicate_chords(const std::vector<InputContextBindings>& contexts, InputMapResult& result) {
    for (const InputContextBindings& context : contexts) {
        std::vector<std::pair<KeyChord, const std::string*>> seen;
        for (const InputBinding& binding : context.bindings) {
            for (const KeyChord& chord : binding.chords) {
                const auto previous = std::find_if(seen.begin(), seen.end(),
                                                   [&](const auto& entry) { return entry.first == chord; });
                if (previous != seen.end()) {
                    report(result, "key '" + to_string(chord) + "' is bound twice in context '" + context.context +
                                       "': '" + *previous->second + "' and '" + binding.action + "'");
                    continue;
                }
                seen.emplace_back(chord, &binding.action);
            }
        }
    }
}

void write_json_string(std::string& out, std::string_view text) {
    out += '"';
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += '"';
}

} // namespace

InputMapResult InputActionMap::loadJson(std::string_view json) {
    std::vector<InputContextBindings> parsed;
    InputMapResult result = parse_contexts(json, parsed);
    if (result.ok) check_duplicate_chords(parsed, result);
    if (result.ok) _contexts = std::move(parsed);
    return result;
}

InputMapResult InputActionMap::applyOverridesJson(std::string_view json) {
    std::vector<InputContextBindings> parsed;
    InputMapResult result = parse_contexts(json, parsed);
    if (!result.ok) return result;

    InputActionMap merged = *this;
    for (InputContextBindings& context : parsed) {
        for (InputBinding& binding : context.bindings) {
            merged.bindingFor(context.context, binding.action).chords = std::move(binding.chords);
        }
    }
    check_duplicate_chords(merged._contexts, result);
    if (result.ok) *this = std::move(merged);
    return result;
}

std::string InputActionMap::toJson() const {
    std::string out = "{\n  \"contexts\": {";
    for (size_t c = 0; c < _contexts.size(); ++c) {
        out += c > 0 ? ",\n    " : "\n    ";
        write_json_string(out, _contexts[c].context);
        out += ": {";
        const std::vector<InputBinding>& bindings = _contexts[c].bindings;
        for (size_t b = 0; b < bindings.size(); ++b) {
            out += b > 0 ? ",\n      " : "\n      ";
            write_json_string(out, bindings[b].action);
            out += ": [";
            for (size_t k = 0; k < bindings[b].chords.size(); ++k) {
                if (k > 0) out += ", ";
                write_json_string(out, to_string(bindings[b].chords[k]));
            }
            out += ']';
        }
        out += "\n    }";
    }
    out += "\n  }\n}\n";
    return out;
}

InputMapResult InputActionMap::bind(std::string_view context, std::string_view action, std::vector<KeyChord> chords) {
    InputActionMap candidate = *this;
    candidate.bindingFor(context, action).chords = std::move(chords);
    InputMapResult result;
    check_duplicate_chords(candidate._contexts, result);
    if (result.ok) *this = std::move(candidate);
    return result;
}

const std::string* InputActionMap::actionFor(std::string_view context, const KeyChord& chord) const {
    const InputContextBindings* found = findContext(context);
    if (found == nullptr) return nullptr;
    for (const InputBinding& binding : found->bindings) {
        if (std::find(binding.chords.begin(), binding.chords.end(), chord) != binding.chords.end()) {
            return &binding.action;
        }
    }
    return nullptr;
}

const std::vector<KeyChord>* InputActionMap::chordsFor(std::string_view context, std::string_view action) const {
    const InputContextBindings* found = findContext(context);
    if (found == nullptr) return nullptr;
    for (const InputBinding& binding : found->bindings) {
        if (binding.action == action) return &binding.chords;
    }
    return nullptr;
}

const InputContextBindings* InputActionMap::findContext(std::string_view context) const {
    for (const InputContextBindings& candidate : _contexts) {
        if (candidate.context == context) return &candidate;
    }
    return nullptr;
}

InputBinding& InputActionMap::bindingFor(std::string_view context, std::string_view action) {
    auto found = std::find_if(_contexts.begin(), _contexts.end(),
                              [&](const InputContextBindings& c) { return c.context == context; });
    if (found == _contexts.end()) {
        _contexts.push_back(InputContextBindings{std::string(context), {}});
        found = std::prev(_contexts.end());
    }
    for (InputBinding& binding : found->bindings) {
        if (binding.action == action) return binding;
    }
    found->bindings.push_back(InputBinding{std::string(action), {}});
    return found->bindings.back();
}

} // namespace gw
