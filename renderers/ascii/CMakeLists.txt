add_library(renderer_ascii MODULE
    src/AsciiRenderer.cpp
    src/AsciiRendererExport.cpp
)

target_link_libraries(renderer_ascii PRIVATE engine_render)
target_compile_features(renderer_ascii PUBLIC cxx_std_20)
set_target_properties(renderer_ascii PROPERTIES PREFIX "" OUTPUT_NAME "renderer_ascii")
