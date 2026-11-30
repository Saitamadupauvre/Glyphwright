include_guard(GLOBAL)

export(TARGETS engine_core engine_render engine_stdlib
    NAMESPACE Glyphwright::
    FILE "${PROJECT_BINARY_DIR}/GlyphwrightTargets.cmake")

configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/GlyphwrightConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/GlyphwrightConfig.cmake"
    @ONLY)
