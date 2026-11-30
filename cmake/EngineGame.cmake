include_guard(GLOBAL)

function(engine_add_game name)
    cmake_parse_arguments(ARG "" "OUTPUT_DIRECTORY" "" ${ARGN})
    if(NOT ARG_OUTPUT_DIRECTORY)
        set(ARG_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
    endif()

    file(GLOB_RECURSE game_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

    set(entry_source "${CMAKE_CURRENT_BINARY_DIR}/gw_game_module_entry.cpp")
    file(WRITE "${entry_source}" "#include \"gw/GameModule.hpp\"\nENGINE_GAME_MODULE()\n")

    add_library(${name} SHARED ${game_sources} "${entry_source}")
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${name} PRIVATE
        Glyphwright::engine_core
        $<COMPILE_ONLY:Glyphwright::engine_stdlib>
        $<COMPILE_ONLY:Glyphwright::engine_render>
    )
    target_compile_features(${name} PRIVATE cxx_std_20)

    set_target_properties(${name} PROPERTIES
        OUTPUT_NAME game_logic
        PREFIX ""
        RUNTIME_OUTPUT_DIRECTORY "$<1:${ARG_OUTPUT_DIRECTORY}>"
        LIBRARY_OUTPUT_DIRECTORY "$<1:${ARG_OUTPUT_DIRECTORY}>"
    )
endfunction()
