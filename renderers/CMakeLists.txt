add_subdirectory(ascii)

option(GW_BUILD_RENDERER_CHAFA "Build the Chafa terminal renderer, the editor default (needs GLib: vcpkg on Windows, libglib2.0-dev elsewhere)" ON)

if(GW_BUILD_RENDERER_CHAFA)
    add_subdirectory(chafa)
endif()
