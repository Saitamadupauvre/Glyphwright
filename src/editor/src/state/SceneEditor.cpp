#include "gw/editor/state/SceneEditor.hpp"
#include <algorithm>
#include <utility>
#include "gw/HierarchyManager.hpp"
#include "gw/editor/commands/scene_commands.hpp"
#include "gw/editor/model/field_value.hpp"

namespace gw::editor {

SceneEditor::SceneEditor(World& world, const ReflectionRegistry& registry, std::vector<ComponentType> types,
                         LogFn log, LockFn locked, SaveFn save)
    : _world(world),
      _registry(registry),
      _types(std::move(types)),
      _log(std::move(log)),
      _locked(std::move(locked)),
      _save(std::move(save)),
      _history(world) {}

std::optional<std::string> SceneEditor::beginFieldEdit(Entity entity, const RowTarget& target) {
    _pending.reset();
    if (!editable()) return std::nullopt;
    const std::optional<ResolvedField> resolved = resolve(entity, target);
    if (!resolved) return std::nullopt;

    const FieldType type = resolved->field->type;
    if (!is_editable(type)) {
        logError(target.component + "." + target.field + " is read-only");
        return std::nullopt;
    }
    std::string text = field_edit_text(type, resolved->address);
    if (type == FieldType::Bool) {
        setField(entity, target, text == "true" ? "false" : "true");
        return std::nullopt;
    }
    _pending = PendingEdit{entity, target};
    return text;
}

void SceneEditor::commitFieldEdit(const std::string& text) {
    if (!_pending) return;
    const PendingEdit pending = *_pending;
    _pending.reset();
    setField(pending.entity, pending.target, text);
}

void SceneEditor::setField(Entity entity, const RowTarget& target, const std::string& text) {
    if (!editable()) return;
    const std::optional<ResolvedField> resolved = resolve(entity, target);
    if (!resolved) return;

    std::optional<std::vector<std::byte>> value = parse_field_value(resolved->field->type, text);
    if (!value) {
        logError("invalid value '" + text + "' for " + target.component + "." + target.field);
        return;
    }
    run(std::make_unique<SetFieldCommand>(entity, *resolved->component,
                                          FieldAddress{target.field, resolved->field->offset}, std::move(*value),
                                          text));
}

std::vector<std::string> SceneEditor::addableComponents(Entity entity) const {
    std::vector<std::string> names;
    if (!_world.isAlive(entity)) return names;
    for (const ComponentType& type : _types) {
        if (std::as_const(_world).getComponentRaw(entity, type.type) == nullptr) names.push_back(type.name);
    }
    return names;
}

void SceneEditor::addComponent(Entity entity, const std::string& name) {
    if (!editable()) return;
    if (const ComponentType* type = knownType(name)) run(std::make_unique<AddComponentCommand>(entity, *type));
}

void SceneEditor::removeComponent(Entity entity, const std::string& name) {
    if (!editable()) return;
    if (const ComponentType* type = knownType(name)) run(std::make_unique<RemoveComponentCommand>(entity, *type));
}

std::optional<Entity> SceneEditor::createEntity() {
    if (!editable()) return std::nullopt;
    auto command = std::make_unique<CreateEntityCommand>();
    const CreateEntityCommand* created = command.get();
    if (!run(std::move(command))) return std::nullopt;
    return created->entity();
}

void SceneEditor::destroyEntity(Entity entity) {
    if (!editable()) return;
    run(std::make_unique<DestroyEntityCommand>(entity, _types));
}

void SceneEditor::setParent(Entity child, Entity parent, Entity beforeSibling) {
    if (!editable()) return;
    run(std::make_unique<SetParentCommand>(child, parent, beforeSibling));
}

std::optional<Entity> SceneEditor::createChildEntity(Entity parent) {
    if (!editable()) return std::nullopt;
    auto command = std::make_unique<CreateChildCommand>(parent);
    const CreateChildCommand* created = command.get();
    if (!run(std::move(command))) return std::nullopt;
    return created->entity();
}

std::vector<ParentChoice> SceneEditor::parentChoices(Entity entity) const {
    std::vector<ParentChoice> choices;
    if (!_world.isAlive(entity)) return choices;
    const Entity current = HierarchyManager::parentOf(_world, entity);
    if (current != kInvalidEntity) choices.push_back(ParentChoice{kInvalidEntity, "None (top level)"});
    const HierarchyManager hierarchy(_world);
    for (const Entity candidate : HierarchyManager::depthFirstOrder(_world)) {
        if (candidate == current || !hierarchy.canSetParent(entity, candidate)) continue;
        choices.push_back(ParentChoice{candidate, "Entity " + std::to_string(candidate.id)});
    }
    return choices;
}

void SceneEditor::moveSibling(Entity entity, int step) {
    if (!editable()) return;
    const Entity parent = HierarchyManager::parentOf(_world, entity);
    if (parent == kInvalidEntity) {
        logError("only child entities can be reordered");
        return;
    }
    const std::vector<Entity> siblings = HierarchyManager::childrenOf(_world, parent);
    const auto found = std::find(siblings.begin(), siblings.end(), entity);
    if (found == siblings.end() || step == 0) return;
    const long long index = found - siblings.begin();
    const long long count = static_cast<long long>(siblings.size());
    const long long target = std::clamp<long long>(index + step, 0, count - 1);
    if (target == index) return;
    const long long before = target > index ? target + 1 : target;
    setParent(entity, parent, before < count ? siblings[static_cast<size_t>(before)] : kInvalidEntity);
}

void SceneEditor::undo() {
    if (editable()) report("Undo: ", _history.undo());
}

void SceneEditor::redo() {
    if (editable()) report("Redo: ", _history.redo());
}

bool SceneEditor::save() {
    if (!editable()) return false;
    if (!_save) {
        logError("this scene cannot be saved");
        return false;
    }
    const std::string error = _save(_world);
    if (!error.empty()) {
        logError(error);
        return false;
    }
    _history.markSaved();
    _log("Scene saved");
    return true;
}

std::optional<SceneEditor::ResolvedField> SceneEditor::resolve(Entity entity, const RowTarget& target) {
    if (!_world.isAlive(entity)) {
        logError("Entity " + std::to_string(entity.id) + " no longer exists");
        return std::nullopt;
    }
    const ComponentType* component = knownType(target.component);
    if (component == nullptr) return std::nullopt;
    const TypeInfo* info = _registry.find(target.component);
    const void* raw = std::as_const(_world).getComponentRaw(entity, component->type);
    if (info == nullptr || raw == nullptr) {
        logError("Entity " + std::to_string(entity.id) + " has no " + target.component);
        return std::nullopt;
    }
    for (const FieldInfo& field : info->fields) {
        if (field.name == target.field) {
            return ResolvedField{component, &field, static_cast<const std::byte*>(raw) + field.offset};
        }
    }
    logError(target.component + " has no field " + target.field);
    return std::nullopt;
}

const ComponentType* SceneEditor::knownType(const std::string& name) {
    const ComponentType* type = find_component_type(_types, name);
    if (type == nullptr) logError("unknown component " + name);
    return type;
}

bool SceneEditor::editable() {
    if (!_locked || !_locked()) return true;
    logError("stop the game before editing the scene");
    return false;
}

bool SceneEditor::run(std::unique_ptr<Command> command) {
    const CommandReport outcome = _history.execute(std::move(command));
    if (!outcome.result.ok || outcome.result.changed) report("", outcome);
    return outcome.result.ok;
}

void SceneEditor::report(const char* prefix, const CommandReport& report) {
    if (!report.result.ok) {
        logError(report.result.error);
        return;
    }
    _log(std::string(prefix) + report.description);
}

void SceneEditor::logError(const std::string& message) { _log("Error: " + message); }

} // namespace gw::editor
