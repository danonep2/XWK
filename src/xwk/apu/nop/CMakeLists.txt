add_library(xwk-apu-nop STATIC)
xe_platform_sources(xwk-apu-nop ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-apu-nop PUBLIC xwk-base xwk-apu)
xe_target_defaults(xwk-apu-nop)
