cmake_minimum_required(VERSION 3.27)
project(Glyphwright C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

if(MSVC)
    add_compile_options(/Zc:preprocessor /utf-8)
endif()

option(GW_BUILD_TESTS "Build Glyphwright unit tests" ON)
option(GW_BUILD_EDITOR "Build the FTXUI editor" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

add_subdirectory(src/engine_core)
add_subdirectory(src/engine_render)
add_subdirectory(src/engine_stdlib)
add_subdirectory(renderers)

include(EngineGame)
include(EnginePackage)

if(GW_BUILD_EDITOR)
    add_subdirectory(src/editor)
    add_subdirectory(samples/demo)
endif()

if(GW_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
