#pragma once
#include <cstddef>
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
    Entity _entity;
    ComponentType _component;
    std::vector<std::byte> _previous;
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

    Entity _entity;
    std::vector<ComponentType> _knownTypes;
    std::vector<Snapshot> _snapshots;
};

} // namespace gw::editor
