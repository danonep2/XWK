add_library(xwk-hid-xinput STATIC)
xe_platform_sources(xwk-hid-xinput ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-hid-xinput PUBLIC xwk-base xwk-hid)
xe_target_defaults(xwk-hid-xinput)
