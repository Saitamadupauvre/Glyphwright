#include "gw/editor/commands/scene_commands.hpp"
#include <algorithm>
#include <cstring>

namespace gw::editor {

namespace {

std::string entity_label(Entity e) { return "Entity " + std::to_string(e.id); }

CommandResult missing_entity(Entity e) { return CommandResult::failure(entity_label(e) + " no longer exists"); }

CommandResult missing_component(Entity e, const ComponentType& component) {
    return CommandResult::failure(entity_label(e) + " has no " + component.name);
}

std::vector<std::byte> copy_bytes(const void* source, size_t size) {
    const std::byte* begin = static_cast<const std::byte*>(source);
    return std::vector<std::byte>(begin, begin + size);
}

CommandResult insert_component(World& world, Entity e, const ComponentType& component,
                               const std::vector<std::byte>& bytes) {
    if (!world.isAlive(e)) return missing_entity(e);
    if (world.getComponentRaw(e, component.type) != nullptr) {
        return CommandResult::failure(entity_label(e) + " already has " + component.name);
    }
    void* slot = world.addComponentRaw(e, component.type, component.size, component.align);
    std::memcpy(slot, bytes.data(), component.size);
    return CommandResult::success();
}

CommandResult erase_component(World& world, Entity e, const ComponentType& component) {
    if (!world.isAlive(e)) return missing_entity(e);
    if (world.getComponentRaw(e, component.type) == nullptr) return missing_component(e, component);
    world.removeComponentRaw(e, component.type);
    return CommandResult::success();
}

} // namespace

SetFieldCommand::SetFieldCommand(Entity entity, ComponentType component, FieldAddress field,
                                 std::vector<std::byte> value, std::string valueText)
    : _entity(entity),
      _component(std::move(component)),
      _field(std::move(field)),
      _value(std::move(value)),
      _valueText(std::move(valueText)) {}

std::byte* SetFieldCommand::fieldBytes(World& world) const {
    void* raw = world.getComponentRaw(_entity, _component.type);
    return raw == nullptr ? nullptr : static_cast<std::byte*>(raw) + _field.offset;
}

CommandResult SetFieldCommand::missingTarget(const World& world) const {
    return world.isAlive(_entity) ? missing_component(_entity, _component) : missing_entity(_entity);
}

CommandResult SetFieldCommand::execute(World& world) {
    std::byte* target = fieldBytes(world);
    if (target == nullptr) return missingTarget(world);
    if (_field.offset + _value.size() > _component.size) {
        return CommandResult::failure(_field.name + " does not fit in " + _component.name);
    }
    if (std::memcmp(target, _value.data(), _value.size()) == 0) return CommandResult::unchanged();

    _previous = copy_bytes(target, _value.size());
    std::memcpy(target, _value.data(), _value.size());
    return CommandResult::success();
}

CommandResult SetFieldCommand::undo(World& world) {
    std::byte* target = fieldBytes(world);
    if (target == nullptr) return missingTarget(world);
    std::memcpy(target, _previous.data(), _previous.size());
    return CommandResult::success();
}

std::string SetFieldCommand::description() const {
    return "set " + _component.name + "." + _field.name + " = " + _valueText + " on " + entity_label(_entity);
}

AddComponentCommand::AddComponentCommand(Entity entity, ComponentType component)
    : _entity(entity), _component(std::move(component)) {}

CommandResult AddComponentCommand::execute(World& world) {
    return insert_component(world, _entity, _component, _component.defaults);
}

CommandResult AddComponentCommand::undo(World& world) { return erase_component(world, _entity, _component); }

std::string AddComponentCommand::description() const {
    return "add " + _component.name + " to " + entity_label(_entity);
}

RemoveComponentCommand::RemoveComponentCommand(Entity entity, ComponentType component)
    : _entity(entity), _component(std::move(component)) {}

CommandResult RemoveComponentCommand::execute(World& world) {
    if (const void* raw = world.getComponentRaw(_entity, _component.type)) {
        _previous = copy_bytes(raw, _component.size);
    }
    return erase_component(world, _entity, _component);
}

CommandResult RemoveComponentCommand::undo(World& world) {
    return insert_component(world, _entity, _component, _previous);
}

std::string RemoveComponentCommand::description() const {
    return "remove " + _component.name + " from " + entity_label(_entity);
}

CommandResult CreateEntityCommand::execute(World& world) {
    if (_entity == kInvalidEntity) {
        _entity = world.createEntity();
        return CommandResult::success();
    }
    if (!world.restoreEntity(_entity)) return CommandResult::failure("cannot recreate " + entity_label(_entity));
    return CommandResult::success();
}

CommandResult CreateEntityCommand::undo(World& world) {
    if (!world.isAlive(_entity)) return missing_entity(_entity);
    world.destroyEntity(_entity);
    return CommandResult::success();
}

std::string CreateEntityCommand::description() const { return "create " + entity_label(_entity); }

DestroyEntityCommand::DestroyEntityCommand(Entity entity, std::vector<ComponentType> knownTypes)
    : _entity(entity), _knownTypes(std::move(knownTypes)) {}

CommandResult DestroyEntityCommand::execute(World& world) {
    if (!world.isAlive(_entity)) return missing_entity(_entity);

    std::vector<Snapshot> snapshots;
    for (const std::type_index type : world.componentTypesOf(_entity)) {
        const auto known = std::find_if(_knownTypes.begin(), _knownTypes.end(),
                                        [&](const ComponentType& candidate) { return candidate.type == type; });
        if (known == _knownTypes.end()) {
            return CommandResult::failure(entity_label(_entity) + " has a component the editor cannot restore");
        }
        snapshots.push_back(Snapshot{*known, copy_bytes(world.getComponentRaw(_entity, type), known->size)});
    }

    _snapshots = std::move(snapshots);
    world.destroyEntity(_entity);
    return CommandResult::success();
}

CommandResult DestroyEntityCommand::undo(World& world) {
    if (!world.restoreEntity(_entity)) return CommandResult::failure("cannot restore " + entity_label(_entity));
    for (const Snapshot& snapshot : _snapshots) {
        const CommandResult restored = insert_component(world, _entity, snapshot.component, snapshot.bytes);
        if (!restored.ok) return restored;
    }
    return CommandResult::success();
}

std::string DestroyEntityCommand::description() const { return "destroy " + entity_label(_entity); }

} // namespace gw::editor
