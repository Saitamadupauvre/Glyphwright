#pragma once
#include <cstdint>

#if defined(_WIN32)
#define GW_GAME_MODULE_EXPORT __declspec(dllexport)
#else
#define GW_GAME_MODULE_EXPORT __attribute__((visibility("default")))
#endif

namespace gw {

constexpr uint32_t kGameModuleAbiVersion = 2;
constexpr const char* kGameModuleEntrySymbol = "gw_game_module_abi_version";

using GameModuleAbiFn = uint32_t (*)();

} // namespace gw

#define ENGINE_GAME_MODULE() \
    extern "C" GW_GAME_MODULE_EXPORT uint32_t gw_game_module_abi_version() { \
        return ::gw::kGameModuleAbiVersion; \
    }
