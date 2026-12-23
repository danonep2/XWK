add_library(xwk-gpu STATIC)
xe_platform_sources(xwk-gpu ${CMAKE_CURRENT_SOURCE_DIR})
if(APPLE)
  # No Vulkan/SPIR-V backend on macOS — remove spirv_* sources
  get_target_property(_gpu_srcs xwk-gpu SOURCES)
  list(FILTER _gpu_srcs EXCLUDE REGEX "spirv_")
  set_target_properties(xwk-gpu PROPERTIES SOURCES "${_gpu_srcs}")
  target_link_libraries(xwk-gpu PUBLIC dxbc fmt snappy xxhash xwk-base xwk-ui)
else()
  target_include_directories(xwk-gpu PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
    ${PROJECT_SOURCE_DIR}/third_party/glslang
  )
  target_link_libraries(xwk-gpu PUBLIC dxbc fmt glslang-spirv snappy xxhash xwk-base xwk-ui)
endif()
xe_target_defaults(xwk-gpu)

if(XWK_BUILD_MISC)
  # Shader compiler tool
  add_executable(xwk-gpu-shader-compiler
    ${CMAKE_CURRENT_SOURCE_DIR}/shader_compiler_main.cc
  )
  if(WIN32)
    target_sources(xwk-gpu-shader-compiler PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_win.cc)
  else()
    target_sources(xwk-gpu-shader-compiler PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_posix.cc)
  endif()
  target_include_directories(xwk-gpu-shader-compiler PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/Vulkan-Headers/include
    ${PROJECT_SOURCE_DIR}/third_party/glslang
  )
  target_link_libraries(xwk-gpu-shader-compiler PRIVATE
    dxbc fmt glslang-spirv snappy xwk-base xwk-gpu xwk-ui xwk-ui-vulkan
  )
  xe_target_defaults(xwk-gpu-shader-compiler)
endif()
