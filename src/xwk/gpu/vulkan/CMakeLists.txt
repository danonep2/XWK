add_library(xwk-gpu-vulkan STATIC)
xe_platform_sources(xwk-gpu-vulkan ${CMAKE_CURRENT_SOURCE_DIR})
xe_shader_rules_spirv(xwk-gpu-vulkan ${CMAKE_CURRENT_SOURCE_DIR}/../shaders)
target_include_directories(xwk-gpu-vulkan PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
  ${PROJECT_SOURCE_DIR}/third_party/glslang
)
target_link_libraries(xwk-gpu-vulkan PUBLIC
  fmt glslang-spirv xxhash xwk-base xwk-gpu xwk-ui xwk-ui-vulkan
)
xe_target_defaults(xwk-gpu-vulkan)

if(XWK_BUILD_MISC)
  # Vulkan trace viewer
  add_executable(xwk-gpu-vulkan-trace-viewer
    ${CMAKE_CURRENT_SOURCE_DIR}/vulkan_trace_viewer_main.cc
  )
  if(WIN32)
    set_target_properties(xwk-gpu-vulkan-trace-viewer PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(xwk-gpu-vulkan-trace-viewer PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_win.cc)
  else()
    target_sources(xwk-gpu-vulkan-trace-viewer PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_posix.cc)
  endif()
  target_include_directories(xwk-gpu-vulkan-trace-viewer PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
    ${PROJECT_SOURCE_DIR}/third_party/glslang
  )
  target_link_libraries(xwk-gpu-vulkan-trace-viewer PRIVATE
    xwk-apu xwk-apu-nop xwk-base xwk-core xwk-cpu
    xwk-gpu xwk-gpu-vulkan xwk-hid xwk-hid-nop
    xwk-kernel xwk-patcher xwk-ui xwk-ui-vulkan xwk-vfs
    aes_128 capstone fmt glslang-spirv imgui libavcodec libavutil mspack snappy xxhash
  )
  if(XE_TARGET_X86_64)
    target_link_libraries(xwk-gpu-vulkan-trace-viewer PRIVATE xwk-cpu-backend-x64)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(xwk-gpu-vulkan-trace-viewer PRIVATE X11 xcb X11-xcb)
  endif()
  xe_target_defaults(xwk-gpu-vulkan-trace-viewer)

  # Vulkan trace dump
  add_executable(xwk-gpu-vulkan-trace-dump
    ${CMAKE_CURRENT_SOURCE_DIR}/vulkan_trace_dump_main.cc
  )
  if(WIN32)
    target_sources(xwk-gpu-vulkan-trace-dump PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_win.cc)
  else()
    target_sources(xwk-gpu-vulkan-trace-dump PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_posix.cc)
  endif()
  target_include_directories(xwk-gpu-vulkan-trace-dump PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
    ${PROJECT_SOURCE_DIR}/third_party/glslang
  )
  target_link_libraries(xwk-gpu-vulkan-trace-dump PRIVATE
    xwk-apu xwk-apu-nop xwk-base xwk-core xwk-cpu
    xwk-gpu xwk-gpu-vulkan xwk-hid xwk-hid-nop
    xwk-kernel xwk-patcher xwk-ui xwk-ui-vulkan xwk-vfs
    aes_128 capstone fmt glslang-spirv imgui libavcodec libavutil mspack snappy xxhash
  )
  if(XE_TARGET_X86_64)
    target_link_libraries(xwk-gpu-vulkan-trace-dump PRIVATE xwk-cpu-backend-x64)
  endif()
  xe_target_defaults(xwk-gpu-vulkan-trace-dump)
endif()
