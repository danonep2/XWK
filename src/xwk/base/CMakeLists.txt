add_library(xwk-base STATIC)
xe_platform_sources(xwk-base ${CMAKE_CURRENT_SOURCE_DIR})
# Exclude console_app_main and main_init files
file(GLOB _base_exclude   "${CMAKE_CURRENT_SOURCE_DIR}/console_app_main_*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/main_init_*.cc"
)
get_target_property(_base_srcs xwk-base SOURCES)
if(_base_exclude AND _base_srcs)
  list(REMOVE_ITEM _base_srcs ${_base_exclude})
  set_target_properties(xwk-base PROPERTIES SOURCES "${_base_srcs}")
endif()
# XWK: the languages of the user interface. New files are found by themselves.
file(GLOB _language_files CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/assets/languages/*.toml")
set(_languages_cc "${CMAKE_CURRENT_BINARY_DIR}/i18n_embedded.cc")
add_custom_command(
  OUTPUT "${_languages_cc}"
  COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tools/languages/embed.py"
    "${_languages_cc}" ${_language_files}
  DEPENDS ${_language_files} "${PROJECT_SOURCE_DIR}/tools/languages/embed.py"
  VERBATIM
)
target_sources(xwk-base PRIVATE "${_languages_cc}")
target_link_libraries(xwk-base PUBLIC fmt)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # Only SDL3's headers: the library is loaded at runtime, see LoadSDL3Library.
  target_include_directories(xwk-base PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/SDL3/include)
endif()
xe_target_defaults(xwk-base)
xe_version_h_sources(xwk-base)

if(XWK_BUILD_TESTS)
  set(CMAKE_FOLDER "tests")
  add_subdirectory(testing)
endif()
