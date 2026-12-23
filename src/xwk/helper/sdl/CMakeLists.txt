add_library(xwk-helper-sdl STATIC)
xe_platform_sources(xwk-helper-sdl ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-helper-sdl PUBLIC SDL3)
xe_target_defaults(xwk-helper-sdl)
