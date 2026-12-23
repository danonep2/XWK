add_library(xwk-gpu-d3d12 STATIC)
xe_platform_sources(xwk-gpu-d3d12 ${CMAKE_CURRENT_SOURCE_DIR})
xe_shader_rules_dxbc(xwk-gpu-d3d12 ${CMAKE_CURRENT_SOURCE_DIR}/../shaders)
target_link_libraries(xwk-gpu-d3d12 PUBLIC
  fmt xxhash xwk-base xwk-gpu xwk-ui xwk-ui-d3d12
)
xe_target_defaults(xwk-gpu-d3d12)

if(XWK_BUILD_MISC)
  # D3D12 trace viewer
  add_executable(xwk-gpu-d3d12-trace-viewer WIN32
    ${CMAKE_CURRENT_SOURCE_DIR}/d3d12_trace_viewer_main.cc
    ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_win.cc
  )
  target_link_libraries(xwk-gpu-d3d12-trace-viewer PRIVATE
    xwk-apu xwk-apu-nop xwk-base xwk-core xwk-cpu
    xwk-gpu xwk-gpu-d3d12 xwk-hid xwk-hid-nop
    xwk-kernel xwk-patcher xwk-ui xwk-ui-d3d12 xwk-vfs
    aes_128 capstone dxbc fmt imgui libavcodec libavutil mspack snappy xxhash
  )
  if(XE_TARGET_X86_64)
    target_link_libraries(xwk-gpu-d3d12-trace-viewer PRIVATE xwk-cpu-backend-x64)
  endif()
  xe_target_defaults(xwk-gpu-d3d12-trace-viewer)

  # D3D12 trace dump
  add_executable(xwk-gpu-d3d12-trace-dump
    ${CMAKE_CURRENT_SOURCE_DIR}/d3d12_trace_dump_main.cc
    ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_win.cc
  )
  target_link_libraries(xwk-gpu-d3d12-trace-dump PRIVATE
    xwk-apu xwk-apu-nop xwk-base xwk-core xwk-cpu
    xwk-gpu xwk-gpu-d3d12 xwk-hid xwk-hid-nop
    xwk-kernel xwk-patcher xwk-ui xwk-ui-d3d12 xwk-vfs
    aes_128 capstone dxbc fmt imgui libavcodec libavutil mspack snappy xxhash
  )
  if(XE_TARGET_X86_64)
    target_link_libraries(xwk-gpu-d3d12-trace-dump PRIVATE xwk-cpu-backend-x64)
  endif()
  xe_target_defaults(xwk-gpu-d3d12-trace-dump)
endif()
