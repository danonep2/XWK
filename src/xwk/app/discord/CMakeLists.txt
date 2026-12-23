add_library(xwk-app-discord STATIC
  ${CMAKE_CURRENT_SOURCE_DIR}/discord_presence.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/discord_presence.h
)
target_include_directories(xwk-app-discord PRIVATE
  ${PROJECT_SOURCE_DIR}/third_party/discord-rpc/src
)
target_link_libraries(xwk-app-discord PUBLIC discord-rpc)
xe_target_defaults(xwk-app-discord)
