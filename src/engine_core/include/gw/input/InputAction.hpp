#pragma once
#include <cstdint>
#include <string_view>

namespace gw {

constexpr uint64_t action_hash(std::string_view name) {
    uint64_t hash = 14695981039346656037ull;
    for (const char c : name) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ull;
    }
    return hash;
}

struct InputAction {
    std::string_view name;
    uint64_t hash = 0;

    constexpr InputAction() = default;
    constexpr explicit InputAction(std::string_view actionName) : name(actionName), hash(action_hash(actionName)) {}

    constexpr bool operator==(const InputAction& other) const { return hash == other.hash; }
};

} // namespace gw
