/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_GAME_LIBRARY_H_
#define XENIA_APP_GAME_LIBRARY_H_

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace xe {
namespace app {

// The games in the folder chosen by the user (cvar "games_folder"). The folder
// is read in another thread; what was read before is kept in a file, so only
// new games take time.
class GameLibrary {
 public:
  struct Game {
    std::filesystem::path path;
    std::string name;
    // 0 if it couldn't be read.
    uint32_t title_id = 0;
    // To notice when the file is replaced.
    uint64_t size = 0;
    int64_t modified = 0;
  };

  // The icons are saved as <title ID>.png in icon_folder.
  GameLibrary(std::filesystem::path cache_path,
              std::filesystem::path icon_folder);
  ~GameLibrary();

  // Reads the folder of the cvar again. Without one, there are no games.
  void Refresh();

  // Changes with the games and the icons.
  uint32_t version() const { return version_; }
  std::vector<Game> games() const;

  bool is_folder_missing() const { return is_folder_missing_; }
  bool is_reading() const { return is_reading_; }
  // Games read and found so far by the current reading.
  uint32_t read_count() const { return read_count_; }
  uint32_t found_count() const { return found_count_; }

 private:
  void Read(std::stop_token stop, std::filesystem::path folder);
  std::vector<Game> LoadCache() const;
  void SaveCache(const std::vector<Game>& games) const;
  void SetGames(std::vector<Game> games);

  std::filesystem::path cache_path_;
  std::filesystem::path icon_folder_;

  mutable std::mutex mutex_;
  std::vector<Game> games_;
  std::atomic<uint32_t> version_ = 0;
  std::atomic<bool> is_folder_missing_ = false;
  std::atomic<bool> is_reading_ = false;
  std::atomic<uint32_t> read_count_ = 0;
  std::atomic<uint32_t> found_count_ = 0;

  // Last, to stop before the rest is destroyed.
  std::jthread thread_;
};

}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_GAME_LIBRARY_H_
