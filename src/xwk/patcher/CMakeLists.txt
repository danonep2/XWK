add_library(xwk-patcher STATIC)
xe_platform_sources(xwk-patcher ${CMAKE_CURRENT_SOURCE_DIR} RECURSIVE)
target_link_libraries(xwk-patcher PUBLIC xwk-base)
xe_target_defaults(xwk-patcher)
