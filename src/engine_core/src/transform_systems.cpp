#include "gw/transform_systems.hpp"
#include <cmath>
#include <numbers>
#include "gw/HierarchyManager.hpp"
#include "gw/System.hpp"
#include "gw/World.hpp"

namespace gw {

namespace {

WorldTransform inherited_transform(World& world, Entity e) {
    Entity ancestor = HierarchyManager::parentOf(world, e);
    for (size_t step = 0; world.isAlive(ancestor) && step < world.aliveCount(); ++step) {
        if (const WorldTransform* found = world.getComponent<WorldTransform>(ancestor)) return *found;
        ancestor = HierarchyManager::parentOf(world, ancestor);
    }
    return WorldTransform{};
}

} // namespace

WorldTransform compose_transform(const WorldTransform& parent, const Transform& local) {
    const float radians = parent.rotation * std::numbers::pi_v<float> / 180.0f;
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    const float x = local.x * parent.scale_x;
    const float y = local.y * parent.scale_y;
    const bool mirrored = parent.scale_x * parent.scale_y < 0.0f;

    WorldTransform result;
    result.x = parent.x + cosine * x - sine * y;
    result.y = parent.y + sine * x + cosine * y;
    result.rotation = parent.rotation + (mirrored ? -local.rotation : local.rotation);
    result.scale_x = parent.scale_x * local.scale_x;
    result.scale_y = parent.scale_y * local.scale_y;
    return result;
}

void update_world_transforms_system(World& world) {
    for (const Entity e : HierarchyManager::depthFirstOrder(world)) {
        const Transform* local = world.getComponent<Transform>(e);
        if (local == nullptr) {
            if (world.getComponent<WorldTransform>(e) != nullptr) world.removeComponent<WorldTransform>(e);
            continue;
        }
        const WorldTransform computed = compose_transform(inherited_transform(world, e), *local);
        if (WorldTransform* cached = world.getComponent<WorldTransform>(e)) {
            *cached = computed;
        } else {
            world.addComponent<WorldTransform>(e, computed);
        }
    }
}

} // namespace gw

ENGINE_SYSTEM(gw::update_world_transforms_system, gw::Phase::Render)
