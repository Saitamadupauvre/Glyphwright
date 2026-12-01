target_sources(gw_tests PRIVATE
    cli/test_Cli.cpp
    cli/test_ProjectScaffold.cpp
    session/test_Project.cpp
    session/test_PlayController.cpp
    session/test_default_renderer.cpp
    session/test_GameBuilder.cpp
    session/test_run_process.cpp
    session/test_PlayLauncher.cpp
    model/test_EntityListModel.cpp
    model/test_InspectorModel.cpp
    model/test_field_value.cpp
    commands/test_CommandStack.cpp
    state/test_SceneEditor.cpp
    panels/test_EntityListPanel.cpp
    panels/test_PropertiesPanel.cpp
    panels/test_FolderPanel.cpp
    panels/test_ViewportPanel.cpp
    panels/test_ConsolePanel.cpp
    state/test_EditorController.cpp
    state/test_editor_bindings.cpp
    app/test_event_key_chord.cpp
    app/test_border_highlight.cpp
    session/test_demo_game.cpp
)

target_link_libraries(gw_tests PRIVATE gw_editor_cli gw_editor_session gw_editor_shell)

add_subdirectory(fixtures)

target_compile_definitions(gw_tests PRIVATE
    GW_SAMPLE_DEMO_DIR="${CMAKE_SOURCE_DIR}/samples/demo"
    GW_DEMO_MODULE_PATH="$<TARGET_FILE:demo>"
)

if(TARGET renderer_chafa)
    set(expected_default_renderer renderer_chafa)
else()
    set(expected_default_renderer renderer_ascii)
endif()
target_compile_definitions(gw_tests PRIVATE
    GW_TEST_DEFAULT_RENDERER_FILE="$<TARGET_FILE_NAME:${expected_default_renderer}>"
    GW_TEST_FALLBACK_RENDERER_FILE="$<TARGET_FILE_NAME:renderer_ascii>"
)

add_dependencies(gw_tests demo)
