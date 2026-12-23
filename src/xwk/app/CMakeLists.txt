# src/xwk/app/CMakeLists.txt - Main XWK executable (xwk).

if(WIN32)
  add_executable(xwk-app WIN32)
else()
  add_executable(xwk-app)
endif()

set_target_properties(xwk-app PROPERTIES OUTPUT_NAME "xwk")

# Main source
target_sources(xwk-app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/xwk_main.cc
)

# Other app sources (emulator_window, profile_dialogs, etc.)
xe_platform_sources(xwk-app ${CMAKE_CURRENT_SOURCE_DIR})

# Platform-specific entry points
if(WIN32)
  target_sources(xwk-app PRIVATE
    ${PROJECT_SOURCE_DIR}/src/xwk/base/main_init_win.cc
    ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_win.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/main_resources.rc
    ${PROJECT_SOURCE_DIR}/src/xwk/base/app_win32.manifest
  )
  if(XE_TARGET_X86_64)
    # main_init_win.cc needs SSE2 only (not AVX)
    set_source_files_properties(
      ${PROJECT_SOURCE_DIR}/src/xwk/base/main_init_win.cc
      PROPERTIES COMPILE_OPTIONS "/arch:SSE2"
    )
  endif()
else()
  target_sources(xwk-app PRIVATE
    ${PROJECT_SOURCE_DIR}/src/xwk/base/main_init_posix.cc
    ${PROJECT_SOURCE_DIR}/src/xwk/ui/windowed_app_main_posix.cc
  )
  if(NOT MSVC AND XE_TARGET_X86_64)
    set_source_files_properties(
      ${PROJECT_SOURCE_DIR}/src/xwk/base/main_init_posix.cc
      PROPERTIES COMPILE_OPTIONS "-msse2;-mno-avx"
    )
  endif()
endif()

target_compile_definitions(xwk-app PRIVATE
  XBYAK_NO_OP_NAMES
  XBYAK_ENABLE_OMITTED_OPERAND
)

# Core libraries (all platforms)
target_link_libraries(xwk-app PRIVATE
  xwk-apu
  xwk-apu-nop
  xwk-base
  xwk-core
  xwk-cpu
  xwk-gpu
  xwk-gpu-null
  xwk-hid
  xwk-hid-nop
  xwk-hid-script
  xwk-kernel
  xwk-patcher
  xwk-ui
  xwk-vfs
  # Third-party
  aes_128
  capstone
  fmt
  dxbc
  discord-rpc
  imgui
  libavcodec
  libavutil
  mspack
  snappy
  xxhash
)

# Vulkan/SPIR-V backends (not macOS)
if(NOT APPLE)
  target_link_libraries(xwk-app PRIVATE
    xwk-gpu-vulkan
    xwk-ui-vulkan
    glslang-spirv
  )
endif()

# Non-Android specific (always true for Windows/Linux)
target_link_libraries(xwk-app PRIVATE
  xwk-app-discord
  xwk-apu-sdl
  xwk-debug-ui
  xwk-helper-sdl
  xwk-hid-sdl
  xwk-hid-keyboard
)

# Architecture-specific backend
if(XE_TARGET_X86_64)
  target_link_libraries(xwk-app PRIVATE xwk-cpu-backend-x64)
elseif(XE_TARGET_AARCH64)
  target_link_libraries(xwk-app PRIVATE xwk-cpu-backend-a64)
endif()

# Platform-specific libraries
if(WIN32)
  target_link_libraries(xwk-app PRIVATE
    xwk-apu-xaudio2
    xwk-gpu-d3d12
    xwk-hid-xinput
    xwk-ui-d3d12
  )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(xwk-app PRIVATE
    X11
    xcb
    X11-xcb
    SDL3
  )
endif()

xe_target_defaults(xwk-app)
