/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_TITLE_FILE_H_
#define XENIA_APP_TITLE_FILE_H_

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace xe {
namespace app {

// What a game file says about itself.
struct TitleFileInfo {
  uint32_t title_id = 0;
  // Empty if unknown.
  std::string name;
  // An image file; empty if there's none.
  std::vector<uint8_t> icon;
};

// Reads a disc image (.iso), a disc archive (.zar) or an executable (.xex)
// without launching it. Takes a fraction of a second or more.
std::optional<TitleFileInfo> ReadTitleFile(const std::filesystem::path& path);

}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_TITLE_FILE_H_
