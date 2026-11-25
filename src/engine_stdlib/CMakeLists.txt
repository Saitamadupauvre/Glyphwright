add_library(engine_stdlib STATIC
    src/components.cpp
    src/render_systems.cpp
)

target_include_directories(engine_stdlib PUBLIC include)
target_link_libraries(engine_stdlib PUBLIC $<COMPILE_ONLY:engine_core> $<COMPILE_ONLY:engine_render>)
target_compile_features(engine_stdlib PUBLIC cxx_std_20)
