#pragma once
#include "gw/Entity.hpp"

namespace gw {

struct Hierarchy {
    Entity parent = kInvalidEntity;
    Entity firstChild = kInvalidEntity;
    Entity lastChild = kInvalidEntity;
    Entity prevSibling = kInvalidEntity;
    Entity nextSibling = kInvalidEntity;
};

} // namespace gw
