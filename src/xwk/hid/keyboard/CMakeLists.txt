add_library(xwk-hid-keyboard STATIC)
xe_platform_sources(xwk-hid-keyboard ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-hid-keyboard PUBLIC xwk-base xwk-hid xwk-ui)
xe_target_defaults(xwk-hid-keyboard)
