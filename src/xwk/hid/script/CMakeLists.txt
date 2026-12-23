add_library(xwk-hid-script STATIC)
xe_platform_sources(xwk-hid-script ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-hid-script PUBLIC xwk-base xwk-hid)
xe_target_defaults(xwk-hid-script)
