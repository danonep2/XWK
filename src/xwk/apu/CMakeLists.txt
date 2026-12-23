add_library(xwk-apu STATIC)
xe_platform_sources(xwk-apu ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(xwk-apu PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/FFmpeg
  ${PROJECT_SOURCE_DIR}/third_party/ffmpeg-xwk
)
target_link_libraries(xwk-apu PUBLIC libavcodec libavutil libavformat xwk-base)
xe_target_defaults(xwk-apu)
