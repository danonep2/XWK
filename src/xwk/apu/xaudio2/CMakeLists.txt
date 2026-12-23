add_library(xwk-apu-xaudio2 STATIC)
xe_platform_sources(xwk-apu-xaudio2 ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(xwk-apu-xaudio2 PUBLIC xwk-base xwk-apu)
xe_target_defaults(xwk-apu-xaudio2)
