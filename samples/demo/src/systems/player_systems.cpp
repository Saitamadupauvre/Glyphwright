#include "components/Player.hpp"
#include "gw/Sprite.hpp"
#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/World.hpp"
#include "gw/input/InputState.hpp"
#include "gw/reflect_macro.hpp"

ENGINE_REFLECT(demo::Player, step)

namespace {

void spawn_player_system(gw::World& world) {
    const gw::Entity player = world.createEntity();
    world.addComponent<gw::Transform>(player, gw::Transform{-2.0f, -8.0f, 0.0f, 4.0f, 2.0f});
    world.addComponent<gw::Sprite>(player, gw::Sprite{0, 0.0f, 0.0f, 3, 0xFFFFFFFFu});
    world.addComponent<demo::Player>(player, demo::Player{});
}

void move_player_system(gw::World& world) {
    const gw::InputState& input = world.singleton<gw::InputState>();
    world.each<gw::Transform, demo::Player>([&](gw::Entity, gw::Transform& transform, demo::Player& player) {
        if (input.isActive("Move.Up")) transform.y -= player.step;
        if (input.isActive("Move.Down")) transform.y += player.step;
        if (input.isActive("Move.Left")) transform.x -= player.step;
        if (input.isActive("Move.Right")) transform.x += player.step;
    });
}

} // namespace

ENGINE_SYSTEM(spawn_player_system, gw::Phase::Init)
ENGINE_SYSTEM(move_player_system, gw::Phase::FixedUpdate)
