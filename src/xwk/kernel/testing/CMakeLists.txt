xe_test_suite(xwk-kernel-tests ${CMAKE_CURRENT_SOURCE_DIR}
  LINKS
    capstone fmt imgui
    xwk-base xwk-core xwk-cpu xwk-gpu
    xwk-kernel xwk-ui xwk-patcher
    $<$<BOOL:${XE_TARGET_X86_64}>:xwk-cpu-backend-x64>
    $<$<BOOL:${XE_TARGET_AARCH64}>:xwk-cpu-backend-a64>
)
