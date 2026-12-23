add_library(xwk-cpu STATIC)
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR})
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR}/backend)
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR}/compiler)
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR}/compiler/passes)
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR}/hir)
xe_platform_sources(xwk-cpu ${CMAKE_CURRENT_SOURCE_DIR}/ppc)
target_include_directories(xwk-cpu PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/llvm/include
)
target_link_libraries(xwk-cpu PUBLIC xwk-base mspack)
xe_target_defaults(xwk-cpu)

if(XWK_BUILD_TESTS)
  set(CMAKE_FOLDER "tests")
  add_subdirectory(testing)
  add_subdirectory(ppc/testing)
endif()
