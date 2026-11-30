#include "gw/System.hpp"
#include "gw/Transform.hpp"
#include "gw/World.hpp"

namespace {

void fixture_shift_system(gw::World& world) {
    world.each<gw::Transform>([](gw::Entity, gw::Transform& transform) { transform.x += 1.0f; });
}

} // namespace

ENGINE_SYSTEM(fixture_shift_system, gw::Phase::Update)
