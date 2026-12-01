#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <vector>
#include "gw/Entity.hpp"
#include "gw/editor/commands/Command.hpp"
#include "gw/editor/commands/ComponentType.hpp"

namespace gw::editor {

struct FieldAddress {
    std::string name;
    size_t offset;
};

class SetFieldCommand : public Command {
public:
    SetFieldCommand(Entity entity, ComponentType component, FieldAddress field, std::vector<std::byte> value,
                    std::string valueText);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

private:
    std::byte* fieldBytes(World& world) const;
    CommandResult missingTarget(const World& world) const;

    Entity _entity;
    ComponentType _component;
    FieldAddress _field;
    std::vector<std::byte> _value;
    std::vector<std::byte> _previous;
    std::string _valueText;
};

class AddComponentCommand : public Command {
public:
    AddComponentCommand(Entity entity, ComponentType component);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

private:
    Entity _entity;
    ComponentType _component;
};

class RemoveComponentCommand : public Command {
public:
    RemoveComponentCommand(Entity entity, ComponentType component);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

private:
    bool removesHierarchy() const;
    CommandResult restoreHierarchy(World& world) const;

    Entity _entity;
    ComponentType _component;
    std::vector<std::byte> _previous;
    Entity _parent = kInvalidEntity;
    Entity _nextSibling = kInvalidEntity;
    std::vector<Entity> _children;
};

class CreateEntityCommand : public Command {
public:
    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

    Entity entity() const { return _entity; }

private:
    Entity _entity = kInvalidEntity;
};

class DestroyEntityCommand : public Command {
public:
    DestroyEntityCommand(Entity entity, std::vector<ComponentType> knownTypes);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

private:
    struct Snapshot {
        ComponentType component;
        std::vector<std::byte> bytes;
    };

    struct EntitySnapshot {
        Entity entity;
        std::vector<Snapshot> components;
    };

    CommandResult capture(World& world, Entity entity, EntitySnapshot& out) const;
    CommandResult reattach(World& world) const;

    Entity _entity;
    std::vector<ComponentType> _knownTypes;
    std::vector<EntitySnapshot> _snapshots;
    Entity _parent = kInvalidEntity;
    Entity _nextSibling = kInvalidEntity;
};

class SetParentCommand : public Command {
public:
    SetParentCommand(Entity child, Entity parent, Entity beforeSibling = kInvalidEntity);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

private:
    Entity _child;
    Entity _parent;
    Entity _beforeSibling;
    Entity _previousParent = kInvalidEntity;
    Entity _previousNextSibling = kInvalidEntity;
    bool _childHadHierarchy = false;
    bool _parentHadHierarchy = false;
};

class CreateChildCommand : public Command {
public:
    explicit CreateChildCommand(Entity parent);

    CommandResult execute(World& world) override;
    CommandResult undo(World& world) override;
    std::string description() const override;

    Entity entity() const { return _create.entity(); }

private:
    Entity _parent;
    CreateEntityCommand _create;
    std::optional<SetParentCommand> _attach;
};

} // namespace gw::editor
