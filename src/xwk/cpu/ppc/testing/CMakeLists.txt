if(NOT XWK_BUILD_TESTS)
  return()
endif()

add_executable(xwk-cpu-ppc-tests
  ${CMAKE_CURRENT_SOURCE_DIR}/ppc_testing_main.cc
)

target_compile_definitions(xwk-cpu-ppc-tests PRIVATE
    XE_SOURCE_ROOT="${PROJECT_SOURCE_DIR}")

# Add platform-specific console app main
if(WIN32)
  target_sources(xwk-cpu-ppc-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_win.cc)
else()
  target_sources(xwk-cpu-ppc-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_posix.cc)
endif()

# Add .s files but exclude from build (they're test data)
file(GLOB _ppc_asm  "${CMAKE_CURRENT_SOURCE_DIR}/*.s")
target_sources(xwk-cpu-ppc-tests PRIVATE ${_ppc_asm})
set_source_files_properties(${_ppc_asm} PROPERTIES HEADER_FILE_ONLY TRUE)

target_link_libraries(xwk-cpu-ppc-tests PRIVATE
  xwk-apu xwk-apu-nop
  xwk-base xwk-core xwk-cpu
  xwk-gpu xwk-gpu-null
  xwk-hid xwk-hid-nop
  xwk-kernel xwk-patcher xwk-ui xwk-vfs
  capstone fmt imgui mspack
)

# Architecture-specific backend
if(XE_TARGET_X86_64)
  target_link_libraries(xwk-cpu-ppc-tests PRIVATE xwk-cpu-backend-x64)
elseif(XE_TARGET_AARCH64)
  target_link_libraries(xwk-cpu-ppc-tests PRIVATE xwk-cpu-backend-a64)
endif()

xe_target_defaults(xwk-cpu-ppc-tests)
add_test(NAME xwk-cpu-ppc-tests COMMAND xwk-cpu-ppc-tests)
