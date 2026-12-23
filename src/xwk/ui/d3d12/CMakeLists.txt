add_library(xwk-ui-d3d12 STATIC)
xe_platform_sources(xwk-ui-d3d12 ${CMAKE_CURRENT_SOURCE_DIR})
xe_shader_rules_dxbc(xwk-ui-d3d12 ${CMAKE_CURRENT_SOURCE_DIR}/../shaders)
target_link_libraries(xwk-ui-d3d12 PUBLIC xwk-base xwk-ui)
xe_target_defaults(xwk-ui-d3d12)

if(XWK_BUILD_MISC)
  # D3D12 window demo
  add_executable(xwk-ui-window-d3d12-demo WIN32
    ${CMAKE_CURRENT_SOURCE_DIR}/../window_demo.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/d3d12_window_demo.cc
    ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_win.cc
  )
  target_link_libraries(xwk-ui-window-d3d12-demo PRIVATE
    fmt imgui xwk-base xwk-ui xwk-ui-d3d12
  )
  xe_target_defaults(xwk-ui-window-d3d12-demo)
endif()
