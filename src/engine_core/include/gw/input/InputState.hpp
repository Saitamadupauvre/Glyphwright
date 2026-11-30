#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include "gw/input/InputAction.hpp"

namespace gw {

constexpr size_t kMaxInputActions = 64;

struct InputActionSet {
    uint64_t hashes[kMaxInputActions] = {};
    uint32_t count = 0;

    bool contains(uint64_t hash) const {
        for (uint32_t i = 0; i < count; ++i) {
            if (hashes[i] == hash) return true;
        }
        return false;
    }

    bool add(uint64_t hash) {
        if (contains(hash)) return true;
        if (count >= kMaxInputActions) return false;
        hashes[count++] = hash;
        return true;
    }

    void clear() { count = 0; }
};

struct InputState {
    InputActionSet pendingFixed;
    InputActionSet pendingUpdate;
    InputActionSet active;

    bool press(std::string_view action) {
        const uint64_t hash = action_hash(action);
        const bool fixedAccepted = pendingFixed.add(hash);
        const bool updateAccepted = pendingUpdate.add(hash);
        return fixedAccepted && updateAccepted;
    }

    bool isActive(std::string_view action) const { return active.contains(action_hash(action)); }

    void beginFixedStep() {
        active = pendingFixed;
        pendingFixed.clear();
    }

    void beginUpdate() {
        active = pendingUpdate;
        pendingUpdate.clear();
    }

    void endPhase() { active.clear(); }
};

} // namespace gw
