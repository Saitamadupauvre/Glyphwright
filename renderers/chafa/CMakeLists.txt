include(cmake/VendorChafa.cmake)

add_library(renderer_chafa MODULE
    src/ChafaRenderer.cpp
    src/ChafaRendererExport.cpp
)

target_link_libraries(renderer_chafa PRIVATE engine_render chafa_vendored)
target_compile_features(renderer_chafa PUBLIC cxx_std_20)
set_target_properties(renderer_chafa PROPERTIES PREFIX "" OUTPUT_NAME "renderer_chafa")

if(WIN32)
    set(glib_bin "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/$<IF:$<CONFIG:Debug>,debug/bin,bin>")
    set(glib_runtime)
    foreach(dll glib-2.0-0 gobject-2.0-0 ffi-8 intl-8 iconv-2)
        list(APPEND glib_runtime "${glib_bin}/${dll}.dll")
    endforeach()
    list(APPEND glib_runtime "${glib_bin}/$<IF:$<CONFIG:Debug>,pcre2-8d,pcre2-8>.dll")
    set_target_properties(renderer_chafa PROPERTIES GW_RUNTIME_FILES "${glib_runtime}")
endif()

function(gw_copy_chafa_renderer target)
    add_dependencies(${target} renderer_chafa)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:renderer_chafa>
            "$<TARGET_GENEX_EVAL:renderer_chafa,$<TARGET_PROPERTY:renderer_chafa,GW_RUNTIME_FILES>>"
            $<TARGET_FILE_DIR:${target}>
        COMMAND_EXPAND_LISTS)
endfunction()
