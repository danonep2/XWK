add_library(xwk-apu-sdl STATIC)
xe_platform_sources(xwk-apu-sdl ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-apu-sdl PUBLIC xwk-apu xwk-base xwk-helper-sdl SDL3)
xe_target_defaults(xwk-apu-sdl)
