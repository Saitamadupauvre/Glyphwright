#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/Velocity.hpp"
#include "gw/World.hpp"

namespace {

void drift_system(gw::World& world) {
    constexpr float dt = 1.0f / 60.0f;
    world.each<gw::Transform, gw::Velocity>([&](gw::Entity, gw::Transform& transform, gw::Velocity& velocity) {
        transform.x += velocity.x * dt;
        transform.y += velocity.y * dt;
    });
}

} // namespace

ENGINE_SYSTEM(drift_system, gw::Phase::FixedUpdate)
