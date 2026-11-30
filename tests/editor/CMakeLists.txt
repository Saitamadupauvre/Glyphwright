target_sources(gw_tests PRIVATE
    cli/test_Cli.cpp
    cli/test_ProjectScaffold.cpp
    session/test_Project.cpp
    session/test_PlayController.cpp
    session/test_default_renderer.cpp
    session/test_ScaffoldedGame.cpp
    model/test_EntityListModel.cpp
    model/test_InspectorModel.cpp
    panels/test_EntityListPanel.cpp
    panels/test_PropertiesPanel.cpp
    panels/test_FolderPanel.cpp
    panels/test_ViewportPanel.cpp
    panels/test_ConsolePanel.cpp
)

target_link_libraries(gw_tests PRIVATE gw_editor_cli gw_editor_session)

add_subdirectory(fixtures)

target_compile_definitions(gw_tests PRIVATE
    GW_SAMPLE_DEMO_DIR="${CMAKE_SOURCE_DIR}/samples/demo"
    GW_TEST_ENGINE_PACKAGE_DIR="${PROJECT_BINARY_DIR}"
    GW_TEST_CMAKE_COMMAND="${CMAKE_COMMAND}"
    GW_TEST_CMAKE_GENERATOR="${CMAKE_GENERATOR}"
    GW_TEST_CMAKE_GENERATOR_PLATFORM="${CMAKE_GENERATOR_PLATFORM}"
    GW_TEST_CMAKE_GENERATOR_TOOLSET="${CMAKE_GENERATOR_TOOLSET}"
    GW_TEST_CMAKE_MAKE_PROGRAM="${CMAKE_MAKE_PROGRAM}"
    GW_TEST_CXX_COMPILER="${CMAKE_CXX_COMPILER}"
    GW_TEST_BUILD_CONFIG="$<CONFIG>"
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
