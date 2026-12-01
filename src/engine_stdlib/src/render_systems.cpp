#include "gw/render_systems.hpp"
#include "gw/DrawBuffer.hpp"
#include "gw/HierarchyManager.hpp"
#include "gw/Sprite.hpp"
#include "gw/System.hpp"
#include "gw/World.hpp"
#include "gw/WorldTransform.hpp"

namespace gw {

void begin_draw_buffer_system(World& world) {
    world.singleton<DrawBuffer>().clear();
}

void render_sprites_system(World& world) {
    DrawBuffer& buffer = world.singleton<DrawBuffer>();
    for (const Entity e : HierarchyManager::depthFirstOrder(world)) {
        const WorldTransform* transform = world.getComponent<WorldTransform>(e);
        const Sprite* sprite = world.getComponent<Sprite>(e);
        if (transform == nullptr || sprite == nullptr) continue;
        DrawCommand command{};
        command.kind = DrawCommandKind::FilledRect;
        command.x = transform->x + sprite->offset_x;
        command.y = transform->y + sprite->offset_y;
        command.w = transform->scale_x;
        command.h = transform->scale_y;
        command.r = static_cast<uint8_t>(sprite->color >> 24);
        command.g = static_cast<uint8_t>(sprite->color >> 16);
        command.b = static_cast<uint8_t>(sprite->color >> 8);
        command.a = static_cast<uint8_t>(sprite->color);
        buffer.push(command, sprite->layer);
    }
    buffer.sortByLayer();
}

} // namespace gw

ENGINE_SYSTEM(gw::begin_draw_buffer_system, gw::Phase::Render)
ENGINE_SYSTEM(gw::render_sprites_system, gw::Phase::Render, gw::After{"gw::begin_draw_buffer_system"},
              gw::After{"gw::update_world_transforms_system"})
