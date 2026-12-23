add_library(xwk-ui-vulkan STATIC)
xe_platform_sources(xwk-ui-vulkan ${CMAKE_CURRENT_SOURCE_DIR})
xe_platform_sources(xwk-ui-vulkan ${CMAKE_CURRENT_SOURCE_DIR}/functions)
xe_shader_rules_spirv(xwk-ui-vulkan ${CMAKE_CURRENT_SOURCE_DIR}/../shaders)
target_include_directories(xwk-ui-vulkan PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
  ${PROJECT_SOURCE_DIR}/third_party/glslang
)
target_link_libraries(xwk-ui-vulkan PUBLIC xwk-base xwk-ui)
xe_target_defaults(xwk-ui-vulkan)

if(XWK_BUILD_MISC)
  # Vulkan window demo
  add_executable(xwk-ui-window-vulkan-demo)
  if(WIN32)
    set_target_properties(xwk-ui-window-vulkan-demo PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(xwk-ui-window-vulkan-demo PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_win.cc)
  else()
    target_sources(xwk-ui-window-vulkan-demo PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_posix.cc)
  endif()
  target_sources(xwk-ui-window-vulkan-demo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../window_demo.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/vulkan_window_demo.cc
  )
  target_include_directories(xwk-ui-window-vulkan-demo PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
  )
  target_link_libraries(xwk-ui-window-vulkan-demo PRIVATE
    fmt imgui xwk-base xwk-ui xwk-ui-vulkan
  )
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(xwk-ui-window-vulkan-demo PRIVATE X11 xcb X11-xcb)
  endif()
  xe_target_defaults(xwk-ui-window-vulkan-demo)
endif()
