#include "gw/editor/commands/scene_commands.hpp"
#include <algorithm>
#include <cstring>
#include "gw/HierarchyManager.hpp"
#include "gw/WorldTransform.hpp"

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

bool RemoveComponentCommand::removesHierarchy() const {
    return _component.type == std::type_index(typeid(Hierarchy));
}

CommandResult RemoveComponentCommand::execute(World& world) {
    if (const void* raw = world.getComponentRaw(_entity, _component.type)) {
        _previous = copy_bytes(raw, _component.size);
    }
    if (removesHierarchy()) {
        _parent = HierarchyManager::parentOf(world, _entity);
        _nextSibling = HierarchyManager::nextSiblingOf(world, _entity);
        _children = HierarchyManager::childrenOf(world, _entity);
    }
    return erase_component(world, _entity, _component);
}

CommandResult RemoveComponentCommand::undo(World& world) {
    if (!removesHierarchy()) return insert_component(world, _entity, _component, _previous);
    const CommandResult inserted = insert_component(world, _entity, _component, _component.defaults);
    return inserted.ok ? restoreHierarchy(world) : inserted;
}

CommandResult RemoveComponentCommand::restoreHierarchy(World& world) const {
    HierarchyManager hierarchy(world);
    if (_parent != kInvalidEntity && !hierarchy.setParent(_entity, _parent, _nextSibling)) {
        return CommandResult::failure("cannot restore the parent of " + entity_label(_entity));
    }
    for (const Entity child : _children) {
        if (!hierarchy.setParent(child, _entity)) {
            return CommandResult::failure("cannot restore the children of " + entity_label(_entity));
        }
    }
    return CommandResult::success();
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

CommandResult DestroyEntityCommand::capture(World& world, Entity entity, EntitySnapshot& out) const {
    out.entity = entity;
    for (const std::type_index type : world.componentTypesOf(entity)) {
        if (type == std::type_index(typeid(WorldTransform))) continue;
        const auto known = std::find_if(_knownTypes.begin(), _knownTypes.end(),
                                        [&](const ComponentType& candidate) { return candidate.type == type; });
        if (known == _knownTypes.end()) {
            return CommandResult::failure(entity_label(entity) + " has a component the editor cannot restore");
        }
        out.components.push_back(Snapshot{*known, copy_bytes(world.getComponentRaw(entity, type), known->size)});
    }
    return CommandResult::success();
}

CommandResult DestroyEntityCommand::execute(World& world) {
    if (!world.isAlive(_entity)) return missing_entity(_entity);

    std::vector<EntitySnapshot> snapshots;
    for (const Entity entity : HierarchyManager::subtreeOf(world, _entity)) {
        EntitySnapshot snapshot;
        const CommandResult captured = capture(world, entity, snapshot);
        if (!captured.ok) return captured;
        snapshots.push_back(std::move(snapshot));
    }

    _snapshots = std::move(snapshots);
    _parent = HierarchyManager::parentOf(world, _entity);
    _nextSibling = HierarchyManager::nextSiblingOf(world, _entity);
    world.destroyEntity(_entity);
    return CommandResult::success();
}

CommandResult DestroyEntityCommand::undo(World& world) {
    for (const EntitySnapshot& entry : _snapshots) {
        if (!world.restoreEntity(entry.entity)) {
            return CommandResult::failure("cannot restore " + entity_label(entry.entity));
        }
        for (const Snapshot& snapshot : entry.components) {
            const CommandResult restored = insert_component(world, entry.entity, snapshot.component, snapshot.bytes);
            if (!restored.ok) return restored;
        }
    }
    return reattach(world);
}

CommandResult DestroyEntityCommand::reattach(World& world) const {
    if (_parent == kInvalidEntity) return CommandResult::success();
    if (Hierarchy* root = world.getComponent<Hierarchy>(_entity)) {
        root->parent = kInvalidEntity;
        root->prevSibling = kInvalidEntity;
        root->nextSibling = kInvalidEntity;
    }
    if (!HierarchyManager(world).setParent(_entity, _parent, _nextSibling)) {
        return CommandResult::failure("cannot restore the parent of " + entity_label(_entity));
    }
    return CommandResult::success();
}

std::string DestroyEntityCommand::description() const { return "destroy " + entity_label(_entity); }

SetParentCommand::SetParentCommand(Entity child, Entity parent, Entity beforeSibling)
    : _child(child), _parent(parent), _beforeSibling(beforeSibling) {}

CommandResult SetParentCommand::execute(World& world) {
    if (!world.isAlive(_child)) return missing_entity(_child);
    HierarchyManager hierarchy(world);
    if (!hierarchy.canSetParent(_child, _parent, _beforeSibling)) {
        return CommandResult::failure("cannot move " + entity_label(_child) + " there");
    }

    _previousParent = HierarchyManager::parentOf(world, _child);
    _previousNextSibling = HierarchyManager::nextSiblingOf(world, _child);
    const bool samePlace = _previousParent == _parent &&
                           (_parent == kInvalidEntity || _previousNextSibling == _beforeSibling);
    if (samePlace) return CommandResult::unchanged();

    _childHadHierarchy = world.getComponent<Hierarchy>(_child) != nullptr;
    _parentHadHierarchy = world.getComponent<Hierarchy>(_parent) != nullptr;
    hierarchy.setParent(_child, _parent, _beforeSibling);
    return CommandResult::success();
}

CommandResult SetParentCommand::undo(World& world) {
    if (!world.isAlive(_child)) return missing_entity(_child);
    if (!HierarchyManager(world).setParent(_child, _previousParent, _previousNextSibling)) {
        return CommandResult::failure("cannot move " + entity_label(_child) + " back");
    }
    if (!_childHadHierarchy && world.getComponent<Hierarchy>(_child) != nullptr) {
        world.removeComponent<Hierarchy>(_child);
    }
    if (!_parentHadHierarchy && world.getComponent<Hierarchy>(_parent) != nullptr) {
        world.removeComponent<Hierarchy>(_parent);
    }
    return CommandResult::success();
}

std::string SetParentCommand::description() const {
    if (_parent == kInvalidEntity) return "unparent " + entity_label(_child);
    return "move " + entity_label(_child) + " under " + entity_label(_parent);
}

CreateChildCommand::CreateChildCommand(Entity parent) : _parent(parent) {}

CommandResult CreateChildCommand::execute(World& world) {
    if (!world.isAlive(_parent)) return missing_entity(_parent);
    const CommandResult created = _create.execute(world);
    if (!created.ok) return created;
    if (!_attach) _attach.emplace(_create.entity(), _parent);
    const CommandResult attached = _attach->execute(world);
    if (!attached.ok) _create.undo(world);
    return attached;
}

CommandResult CreateChildCommand::undo(World& world) {
    if (!_attach) return CommandResult::failure("nothing was created under " + entity_label(_parent));
    const CommandResult detached = _attach->undo(world);
    return detached.ok ? _create.undo(world) : detached;
}

std::string CreateChildCommand::description() const {
    return "create " + entity_label(_create.entity()) + " under " + entity_label(_parent);
}

} // namespace gw::editor
