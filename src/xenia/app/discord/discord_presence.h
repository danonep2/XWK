/**
******************************************************************************
* Xenia : Xbox 360 Emulator Research Project                                 *
******************************************************************************
* Copyright 2020 Ben Vanik. All rights reserved.                             *
* Released under the BSD license - see LICENSE in the root for more details. *
******************************************************************************
*/

#ifndef XENIA_DISCORD_DISCORD_PRESENCE_H_
#define XENIA_DISCORD_DISCORD_PRESENCE_H_

#include <string>

namespace xe {
namespace discord {

class DiscordPresence {
 public:
  // app_id: the Discord application to report as (must not be empty).
  static void Initialize(const std::string& app_id);
  static void NotPlaying();
  static void PlayingTitle(const std::string_view game_title);
  static void Shutdown();
};

}  // namespace discord
}  // namespace xe

#endif  // XENIA_DISCORD_DISCORD_PRESENCE_H_
