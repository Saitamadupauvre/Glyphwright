#include "gw/editor/session/default_renderer.hpp"
#include <string>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace gw::editor::session {

namespace fs = std::filesystem;

fs::path executable_directory() {
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) return {};
        if (length < buffer.size()) {
            buffer.resize(length);
            return fs::path(buffer).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    ::_NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    if (::_NSGetExecutablePath(buffer.data(), &size) != 0) return {};
    return fs::path(buffer.c_str()).parent_path();
#else
    std::error_code ec;
    const fs::path executable = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path{} : executable.parent_path();
#endif
}

fs::path resolve_renderer_path(const fs::path& requested, const fs::path& executableDirectory) {
    if (!requested.empty()) return requested;
    const fs::path preferred = executableDirectory / GW_DEFAULT_RENDERER_FILE;
    std::error_code error;
    if (fs::exists(preferred, error)) return preferred;
    return executableDirectory / GW_FALLBACK_RENDERER_FILE;
}

} // namespace gw::editor::session
