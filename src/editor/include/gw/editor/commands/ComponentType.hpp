#pragma once
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace gw::editor {

struct ComponentType {
    std::type_index type;
    std::string name;
    size_t size;
    size_t align;
    std::vector<std::byte> defaults;
};

template <typename T>
ComponentType make_component_type(std::string name) {
    static_assert(std::is_trivially_copyable_v<T>);
    const T value{};
    std::vector<std::byte> defaults(sizeof(T));
    std::memcpy(defaults.data(), &value, sizeof(T));
    return ComponentType{std::type_index(typeid(T)), std::move(name), sizeof(T), alignof(T), std::move(defaults)};
}

inline const ComponentType* find_component_type(const std::vector<ComponentType>& types, std::string_view name) {
    for (const ComponentType& type : types) {
        if (type.name == name) return &type;
    }
    return nullptr;
}

} // namespace gw::editor
