#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "gw/Entity.hpp"
#include "gw/Reflection.hpp"
#include "gw/World.hpp"
#include "gw/editor/PanelView.hpp"
#include "gw/editor/state/EditorHost.hpp"
#include "gw/editor/commands/CommandStack.hpp"
#include "gw/editor/commands/ComponentType.hpp"

namespace gw::editor {

class SceneEditor {
public:
    using LogFn = std::function<void(const std::string&)>;
    using LockFn = std::function<bool()>;
    using SaveFn = std::function<std::string(const World&)>;

    SceneEditor(World& world, const ReflectionRegistry& registry, std::vector<ComponentType> types, LogFn log,
                LockFn locked = {}, SaveFn save = {});

    std::optional<std::string> beginFieldEdit(Entity entity, const RowTarget& target);
    void commitFieldEdit(const std::string& text);
    void setField(Entity entity, const RowTarget& target, const std::string& text);

    std::vector<std::string> addableComponents(Entity entity) const;
    void addComponent(Entity entity, const std::string& name);
    void removeComponent(Entity entity, const std::string& name);

    std::optional<Entity> createEntity();
    void destroyEntity(Entity entity);
    void setParent(Entity child, Entity parent, Entity beforeSibling = kInvalidEntity);
    std::optional<Entity> createChildEntity(Entity parent);
    std::vector<ParentChoice> parentChoices(Entity entity) const;
    void moveSibling(Entity entity, int step);

    void undo();
    void redo();

    bool save();
    bool hasUnsavedChanges() const { return _history.dirty(); }

private:
    struct PendingEdit {
        Entity entity;
        RowTarget target;
    };

    struct ResolvedField {
        const ComponentType* component;
        const FieldInfo* field;
        const std::byte* address;
    };

    std::optional<ResolvedField> resolve(Entity entity, const RowTarget& target);
    const ComponentType* knownType(const std::string& name);
    bool editable();
    bool run(std::unique_ptr<Command> command);
    void report(const char* prefix, const CommandReport& report);
    void logError(const std::string& message);

    World& _world;
    const ReflectionRegistry& _registry;
    std::vector<ComponentType> _types;
    LogFn _log;
    LockFn _locked;
    SaveFn _save;
    CommandStack _history;
    std::optional<PendingEdit> _pending;
};

} // namespace gw::editor
