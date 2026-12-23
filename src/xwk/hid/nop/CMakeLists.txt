add_library(xwk-hid-nop STATIC)
xe_platform_sources(xwk-hid-nop ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-hid-nop PUBLIC xwk-base xwk-hid)
xe_target_defaults(xwk-hid-nop)
