include(FetchContent)
FetchContent_Declare(ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
    GIT_TAG v7.0.3
)
FetchContent_MakeAvailable(ftxui)

FetchContent_Declare(clap
    GIT_REPOSITORY https://github.com/lucaspujol/clap.git
    GIT_TAG main
)
FetchContent_MakeAvailable(clap)

add_library(gw_editor_models STATIC
    src/model/EntityListModel.cpp
    src/model/InspectorModel.cpp
    src/model/field_value.cpp
    src/commands/CommandStack.cpp
    src/commands/scene_commands.cpp
    src/state/SceneEditor.cpp
    src/panels/EntityListPanel.cpp
    src/panels/PropertiesPanel.cpp
    src/panels/FolderPanel.cpp
    src/panels/ViewportPanel.cpp
    src/panels/ConsolePanel.cpp
    src/state/tree_rows.cpp
    src/state/EditorController.cpp
    src/state/editor_bindings.cpp
)

target_include_directories(gw_editor_models PUBLIC include)
target_link_libraries(gw_editor_models PUBLIC $<COMPILE_ONLY:engine_core> engine_render ftxui::dom)
target_compile_features(gw_editor_models PUBLIC cxx_std_20)

add_library(gw_editor_session STATIC
    src/session/Project.cpp
    src/session/PlayController.cpp
    src/session/PlayLauncher.cpp
    src/session/GameBuilder.cpp
    src/session/run_process.cpp
    src/session/default_renderer.cpp
)

target_include_directories(gw_editor_session PUBLIC include)
target_link_libraries(gw_editor_session PUBLIC
    engine_core
    gw_editor_cli
    $<COMPILE_ONLY:engine_stdlib>
    $<COMPILE_ONLY:engine_render>
)
target_compile_features(gw_editor_session PUBLIC cxx_std_20)
if(TARGET renderer_chafa)
    set(default_renderer renderer_chafa)
else()
    set(default_renderer renderer_ascii)
endif()
target_compile_definitions(gw_editor_session PRIVATE
    GW_DEFAULT_RENDERER_FILE="$<TARGET_FILE_NAME:${default_renderer}>"
    GW_FALLBACK_RENDERER_FILE="$<TARGET_FILE_NAME:renderer_ascii>"
    GW_ENGINE_PACKAGE_DIR="${PROJECT_BINARY_DIR}"
    GW_BUILD_CMAKE_COMMAND="${CMAKE_COMMAND}"
    GW_BUILD_GENERATOR="${CMAKE_GENERATOR}"
    GW_BUILD_GENERATOR_PLATFORM="${CMAKE_GENERATOR_PLATFORM}"
    GW_BUILD_GENERATOR_TOOLSET="${CMAKE_GENERATOR_TOOLSET}"
    GW_BUILD_MAKE_PROGRAM="${CMAKE_MAKE_PROGRAM}"
    GW_BUILD_CXX_COMPILER="${CMAKE_CXX_COMPILER}"
    GW_BUILD_CONFIG="$<CONFIG>"
)

add_library(gw_editor_shell STATIC
    src/app/EditorApp.cpp
    src/app/event_key_chord.cpp
    src/app/console_input.cpp
    src/app/border_highlight.cpp
)

target_include_directories(gw_editor_shell PUBLIC include)
target_link_libraries(gw_editor_shell PUBLIC
    gw_editor_models
    gw_editor_session
    ftxui::screen
    ftxui::dom
    ftxui::component
)
target_compile_features(gw_editor_shell PUBLIC cxx_std_20)

add_library(gw_editor_cli STATIC
    src/cli/cli.cpp
    src/cli/project_locator.cpp
    src/cli/project_scaffold.cpp
)

target_include_directories(gw_editor_cli PUBLIC include)
target_link_libraries(gw_editor_cli PUBLIC clap::clap)
target_compile_features(gw_editor_cli PUBLIC cxx_std_20)

add_executable(editor
    src/main.cpp
)

target_link_libraries(editor PRIVATE
    gw_editor_models
    gw_editor_shell
    gw_editor_session
    gw_editor_cli
    engine_core
    $<LINK_LIBRARY:WHOLE_ARCHIVE,engine_stdlib>
)

gw_copy_runtime_dlls(editor)

add_dependencies(editor renderer_ascii)
add_custom_command(TARGET editor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:renderer_ascii> $<TARGET_FILE_DIR:editor>)
if(TARGET renderer_chafa)
    gw_copy_chafa_renderer(editor)
endif()

target_compile_features(editor PRIVATE cxx_std_20)
