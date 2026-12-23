add_library(xwk-debug-ui STATIC)
xe_platform_sources(xwk-debug-ui ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-debug-ui PUBLIC imgui xwk-base xwk-cpu xwk-ui)
xe_target_defaults(xwk-debug-ui)
