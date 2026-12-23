add_library(xwk-hid-sdl STATIC)
xe_platform_sources(xwk-hid-sdl ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-hid-sdl PUBLIC xwk-base xwk-hid xwk-ui SDL3)
xe_target_defaults(xwk-hid-sdl)
