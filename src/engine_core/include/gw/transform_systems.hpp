#pragma once
#include "gw/Transform.hpp"
#include "gw/WorldTransform.hpp"

namespace gw {

class World;

WorldTransform compose_transform(const WorldTransform& parent, const Transform& local);

void update_world_transforms_system(World& world);

} // namespace gw
