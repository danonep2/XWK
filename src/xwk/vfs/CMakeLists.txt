add_library(xwk-vfs STATIC)
xe_platform_sources(xwk-vfs ${CMAKE_CURRENT_SOURCE_DIR} RECURSIVE)
# Exclude vfs_dump.cc
file(GLOB _vfs_dump  "${CMAKE_CURRENT_SOURCE_DIR}/vfs_dump.cc")
get_target_property(_vfs_srcs xwk-vfs SOURCES)
if(_vfs_dump AND _vfs_srcs)
  list(REMOVE_ITEM _vfs_srcs ${_vfs_dump})
  set_target_properties(xwk-vfs PROPERTIES SOURCES "${_vfs_srcs}")
endif()
target_link_libraries(xwk-vfs PUBLIC xwk-base zstd zarchive)
xe_target_defaults(xwk-vfs)

if(XWK_BUILD_MISC)
  # VFS dump tool
  add_executable(xwk-vfs-dump
    ${CMAKE_CURRENT_SOURCE_DIR}/vfs_dump.cc
  )
  if(WIN32)
    target_sources(xwk-vfs-dump PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_win.cc)
  else()
    target_sources(xwk-vfs-dump PRIVATE
      ${PROJECT_SOURCE_DIR}/src/xwk/base/console_app_main_posix.cc)
  endif()
  target_link_libraries(xwk-vfs-dump PRIVATE fmt xwk-base xwk-vfs)
  xe_target_defaults(xwk-vfs-dump)
endif()

if(XWK_BUILD_TESTS)
  set(CMAKE_FOLDER "tests")
  add_subdirectory(testing)
endif()
