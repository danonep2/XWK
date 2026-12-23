add_library(xwk-cpu-backend-a64 STATIC)
xe_platform_sources(xwk-cpu-backend-a64 ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(xwk-cpu-backend-a64 PRIVATE
  CAPSTONE_HAS_ARM64
  CAPSTONE_USE_SYS_DYN_MEM
)
target_include_directories(xwk-cpu-backend-a64 PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/capstone/include
  ${PROJECT_SOURCE_DIR}/third_party/xbyak_aarch64/xbyak_aarch64
)
target_link_libraries(xwk-cpu-backend-a64 PUBLIC capstone fmt xwk-base xwk-cpu xbyak_aarch64)
xe_target_defaults(xwk-cpu-backend-a64)
