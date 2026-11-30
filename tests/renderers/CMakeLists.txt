target_sources(gw_tests PRIVATE
    test_AsciiRenderer.cpp
    ${CMAKE_SOURCE_DIR}/renderers/ascii/src/AsciiRenderer.cpp
    test_DrawCommand.cpp
    test_RendererExportMacro.cpp
    test_RendererLoader.cpp
)

if(GW_BUILD_RENDERER_CHAFA AND GW_BUILD_EDITOR)
    target_sources(gw_tests PRIVATE
        test_ChafaRenderer.cpp
        ${CMAKE_SOURCE_DIR}/renderers/chafa/src/ChafaRenderer.cpp
    )
    target_include_directories(gw_tests PRIVATE ${CMAKE_SOURCE_DIR}/renderers/chafa/src)
    target_link_libraries(gw_tests PRIVATE chafa_vendored)
endif()

target_include_directories(gw_tests PRIVATE ${CMAKE_SOURCE_DIR}/renderers/ascii/src)
add_dependencies(gw_tests renderer_ascii)
target_compile_definitions(gw_tests PRIVATE
    GW_TEST_RENDERER_ASCII_PATH="$<TARGET_FILE:renderer_ascii>"
)

add_subdirectory(fixtures)
