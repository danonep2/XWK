add_library(xwk-gpu-null STATIC)
xe_platform_sources(xwk-gpu-null ${CMAKE_CURRENT_SOURCE_DIR})
if(APPLE)
  target_link_libraries(xwk-gpu-null PUBLIC xwk-base xwk-gpu xwk-ui xxhash)
else()
  target_include_directories(xwk-gpu-null PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
  )
  target_link_libraries(xwk-gpu-null PUBLIC xwk-base xwk-gpu xwk-ui xwk-ui-vulkan xxhash)
endif()
xe_target_defaults(xwk-gpu-null)
