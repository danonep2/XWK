/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/game_library.h"

#include <algorithm>
#include <fstream>
#include <optional>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wabsolute-value"
#endif
#include "third_party/tomlplusplus/toml.hpp"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "third_party/fmt/include/fmt/format.h"
#include "xenia/app/title_file.h"
#include "xenia/base/cvar.h"
#include "xenia/base/logging.h"
#include "xenia/base/string.h"
#include "xenia/base/threading.h"

DEFINE_path(games_folder, "",
            "Folder with the games listed in the main window: disc images "
            "(.iso), disc archives (.zar) and extracted games (folders with a "
            "default.xex), also in its subfolders. Empty for none.",
            "General");

namespace xe {
namespace app {

namespace {

// Subfolders of the folder that are searched.
constexpr int kMaxDepth = 5;

std::string LowerExtension(const std::filesystem::path& path) {
  return xe::utf8::lower_ascii(xe::path_to_utf8(path.extension()));
}

// The name until the game is read: of the file, or of the folder of an
// extracted game.
std::string NameFromPath(const std::filesystem::path& path) {
  return xe::path_to_utf8(LowerExtension(path) == ".xex"
                              ? path.parent_path().filename()
                              : path.stem());
}

std::vector<std::filesystem::path> FindFiles(
    const std::stop_token& stop, const std::filesystem::path& folder) {
  std::vector<std::filesystem::path> files;
  std::error_code error;
  std::filesystem::recursive_directory_iterator it(
      folder, std::filesystem::directory_options::skip_permission_denied,
      error);
  const std::filesystem::recursive_directory_iterator end;
  const std::filesystem::path folder_xex = folder / "default.xex";
  if (std::filesystem::is_regular_file(folder_xex, error)) {
    return {folder_xex};
  }
  while (it != end && !stop.stop_requested()) {
    std::error_code entry_error;
    const std::filesystem::path& path = it->path();
    if (it->is_directory(entry_error)) {
      const std::filesystem::path xex = path / "default.xex";
      if (std::filesystem::is_regular_file(xex, entry_error)) {
        files.push_back(xex);
        // The rest of an extracted game.
        it.disable_recursion_pending();
      } else if (it.depth() >= kMaxDepth) {
        it.disable_recursion_pending();
      }
    } else if (it->is_regular_file(entry_error)) {
      const std::string extension = LowerExtension(path);
      if (extension == ".iso" || extension == ".zar") {
        files.push_back(path);
      }
    }
    it.increment(error);
    if (error) {
      XELOGW("Games folder: stopped at an error: {}", error.message());
      break;
    }
  }
  return files;
}

}  // namespace

GameLibrary::GameLibrary(std::filesystem::path cache_path,
                         std::filesystem::path icon_folder)
    : cache_path_(std::move(cache_path)),
      icon_folder_(std::move(icon_folder)) {}

GameLibrary::~GameLibrary() = default;

std::vector<GameLibrary::Game> GameLibrary::games() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return games_;
}

void GameLibrary::SetGames(std::vector<Game> games) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    games_ = std::move(games);
  }
  ++version_;
}

void GameLibrary::Refresh() {
  // Waits for the previous reading, that stops after the current game.
  thread_ = {};
  is_reading_ = false;
  if (cvars::games_folder.empty()) {
    SetGames({});
    return;
  }
  is_folder_missing_ = false;
  read_count_ = 0;
  found_count_ = 0;
  is_reading_ = true;
  thread_ =
      std::jthread([this, folder = cvars::games_folder](std::stop_token stop) {
        xe::threading::set_name("Games folder");
        Read(stop, folder);
        is_reading_ = false;
        ++version_;
      });
}

void GameLibrary::Read(std::stop_token stop, std::filesystem::path folder) {
  std::error_code folder_error;
  is_folder_missing_ = !std::filesystem::is_directory(folder, folder_error);
  if (is_folder_missing_) {
    XELOGW("Games folder: {} not found", folder);
    SetGames({});
    return;
  }
  const std::vector<std::filesystem::path> files = FindFiles(stop, folder);
  if (stop.stop_requested()) {
    return;
  }
  found_count_ = uint32_t(files.size());

  // Everything is listed at once, then the new games get their names.
  const std::vector<Game> cache = LoadCache();
  std::vector<Game> games;
  std::vector<size_t> unread;
  for (const std::filesystem::path& path : files) {
    Game game;
    game.path = path;
    std::error_code error;
    game.size = std::filesystem::file_size(path, error);
    const auto modified = std::filesystem::last_write_time(path, error);
    game.modified = int64_t(modified.time_since_epoch().count());
    const auto cached = std::ranges::find(cache, path, &Game::path);
    if (cached != cache.cend() && cached->size == game.size &&
        cached->modified == game.modified) {
      game = *cached;
      ++read_count_;
    } else {
      game.name = NameFromPath(path);
      unread.push_back(games.size());
    }
    games.push_back(std::move(game));
  }
  SetGames(games);

  for (const size_t index : unread) {
    if (stop.stop_requested()) {
      break;
    }
    Game& game = games[index];
    const std::optional<TitleFileInfo> info = ReadTitleFile(game.path);
    if (info) {
      game.title_id = info->title_id;
      if (!info->name.empty()) {
        game.name = info->name;
      }
      if (!info->icon.empty()) {
        std::error_code error;
        std::filesystem::create_directories(icon_folder_, error);
        std::ofstream icon(
            icon_folder_ / fmt::format("{:08X}.png", info->title_id),
            std::ios::binary | std::ios::trunc);
        icon.write(reinterpret_cast<const char*>(info->icon.data()),
                   std::streamsize(info->icon.size()));
      }
    } else {
      XELOGW("Games folder: can't read the name of {}", game.path);
    }
    ++read_count_;
    SetGames(games);
  }
  if (!stop.stop_requested()) {
    SaveCache(games);
    XELOGI("Games folder: {} games, {} new", games.size(), unread.size());
  }
}

std::vector<GameLibrary::Game> GameLibrary::LoadCache() const {
  std::ifstream file(cache_path_);
  if (!file.is_open()) {
    return {};
  }
  std::vector<Game> games;
  try {
    const toml::table table = toml::parse(file);
    const toml::array* entries = table["games"].as_array();
    if (!entries) {
      return {};
    }
    for (const toml::node& node : *entries) {
      const toml::table* entry = node.as_table();
      if (!entry) {
        continue;
      }
      Game game;
      game.path = xe::to_path((*entry)["path"].value_or(std::string()));
      game.name = (*entry)["name"].value_or(std::string());
      game.title_id = uint32_t((*entry)["title_id"].value_or(int64_t(0)));
      game.size = uint64_t((*entry)["size"].value_or(int64_t(0)));
      game.modified = (*entry)["modified"].value_or(int64_t(0));
      games.push_back(std::move(game));
    }
  } catch (const toml::parse_error& error) {
    XELOGW("Games folder: can't read the saved list: {}", error.what());
    return {};
  }
  return games;
}

void GameLibrary::SaveCache(const std::vector<Game>& games) const {
  toml::array entries;
  for (const Game& game : games) {
    entries.push_back(toml::table{{"path", xe::path_to_utf8(game.path)},
                                  {"name", game.name},
                                  {"title_id", int64_t(game.title_id)},
                                  {"size", int64_t(game.size)},
                                  {"modified", game.modified}});
  }
  std::ofstream file(cache_path_, std::ios::trunc);
  file << toml::table{{"games", std::move(entries)}};
  if (!file) {
    XELOGE("Games folder: can't save the list in {}", cache_path_);
  }
}

}  // namespace app
}  // namespace xe
