add_library(engine_core SHARED
    src/native_components.cpp
    src/HierarchyManager.cpp
    src/transform_systems.cpp
    src/GameLoop.cpp
    src/Reflection.cpp
    src/SystemRegistry.cpp
    src/World.cpp
    src/input/KeyChord.cpp
    src/input/InputActionMap.cpp
    src/input/InputContextStack.cpp
    src/scene/JsonValue.cpp
    src/scene/SceneBinary.cpp
    src/scene/SceneJson.cpp
)
add_library(Glyphwright::engine_core ALIAS engine_core)

target_include_directories(engine_core PUBLIC include)
target_include_directories(engine_core PRIVATE src/scene)
target_compile_features(engine_core PUBLIC cxx_std_20)
target_compile_options(engine_core PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:preprocessor;/utf-8>")

set_target_properties(engine_core PROPERTIES
    WINDOWS_EXPORT_ALL_SYMBOLS ON
    OUTPUT_NAME gw_engine_core
)

function(gw_copy_runtime_dlls target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
        COMMAND_EXPAND_LISTS)
endfunction()
