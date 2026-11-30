include(FetchContent)

FetchContent_Declare(
    chafa_src
    GIT_REPOSITORY https://github.com/hpjansson/chafa.git
    GIT_TAG        1.18.2
    GIT_SHALLOW    TRUE
    GIT_CONFIG     core.autocrlf=false
    SOURCE_SUBDIR  gw-chafa-has-no-cmake
)
FetchContent_MakeAvailable(chafa_src)

if(MSVC)
    set(smolscale_header "${chafa_src_SOURCE_DIR}/chafa/internal/smolscale/smolscale-private.h")
    set(gnu_alloc [[  ({ void *p; *(r) = _SMOL_ALLOC ((s) + (a)); p = (void *) (((uintptr_t) (*(r)) + (a)) & ~((a) - 1)); (p); })]])
    set(standard_alloc [[  (*(r) = _SMOL_ALLOC ((s) + (a)), (void *) (((uintptr_t) (*(r)) + (a)) & ~((uintptr_t) (a) - 1)))]])
    file(READ "${smolscale_header}" smolscale_text)
    string(FIND "${smolscale_text}" "${standard_alloc}" already_patched)
    if(already_patched EQUAL -1)
        string(FIND "${smolscale_text}" "${gnu_alloc}" patch_target)
        if(patch_target EQUAL -1)
            message(FATAL_ERROR "Chafa MSVC patch no longer applies to ${smolscale_header}")
        endif()
        string(REPLACE "${gnu_alloc}" "${standard_alloc}" smolscale_text "${smolscale_text}")
        file(WRITE "${smolscale_header}" "${smolscale_text}")
    endif()
endif()

set(CHAFA_MAJOR_VERSION 1)
set(CHAFA_MINOR_VERSION 18)
set(CHAFA_MICRO_VERSION 2)
set(chafa_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file("${chafa_src_SOURCE_DIR}/chafa/chafaconfig.h.in" "${chafa_generated}/chafaconfig.h" @ONLY)
file(CONFIGURE OUTPUT "${chafa_generated}/config.h" CONTENT "#define CHAFA_VERSION \"1.18.2\"\n")

file(GLOB chafa_sources
    "${chafa_src_SOURCE_DIR}/chafa/*.c"
    "${chafa_src_SOURCE_DIR}/chafa/internal/*.c")
list(FILTER chafa_sources EXCLUDE REGEX "chafa-(avx2|mmx|sse41|popcnt)\\.c$")

add_library(chafa_vendored STATIC
    ${chafa_sources}
    "${chafa_src_SOURCE_DIR}/chafa/internal/smolscale/smolscale.c"
    "${chafa_src_SOURCE_DIR}/chafa/internal/smolscale/smolscale-generic.c")

set_target_properties(chafa_vendored PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 11)
target_include_directories(chafa_vendored PUBLIC
    "${chafa_generated}"
    "${chafa_src_SOURCE_DIR}"
    "${chafa_src_SOURCE_DIR}/chafa")
target_compile_definitions(chafa_vendored PRIVATE CHAFA_COMPILATION)

if(MSVC)
    target_compile_definitions(chafa_vendored PRIVATE SMOL_DISABLE_ASSUME_ALIGNED)
    target_compile_options(chafa_vendored PRIVATE
        "/FI${CMAKE_CURRENT_LIST_DIR}/msvc_compat.h" /wd4113 /wd4293)

    if(NOT DEFINED VCPKG_INSTALLED_DIR)
        message(FATAL_ERROR "The Chafa renderer needs the vcpkg toolchain: set VCPKG_ROOT and use a CMake preset.")
    endif()
    set(glib_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    foreach(name glib gobject)
        find_library(GW_${name}_RELEASE NAMES ${name}-2.0 PATHS "${glib_root}/lib" NO_DEFAULT_PATH REQUIRED)
        find_library(GW_${name}_DEBUG NAMES ${name}-2.0 PATHS "${glib_root}/debug/lib" NO_DEFAULT_PATH REQUIRED)
        target_link_libraries(chafa_vendored PUBLIC optimized "${GW_${name}_RELEASE}" debug "${GW_${name}_DEBUG}")
    endforeach()
    target_include_directories(chafa_vendored PUBLIC
        "${glib_root}/include"
        "${glib_root}/include/glib-2.0"
        "$<IF:$<CONFIG:Debug>,${glib_root}/debug/lib,${glib_root}/lib>/glib-2.0/include")
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GW_GLIB REQUIRED IMPORTED_TARGET glib-2.0 gobject-2.0)
    target_link_libraries(chafa_vendored PUBLIC PkgConfig::GW_GLIB m)
endif()
