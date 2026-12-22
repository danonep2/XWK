/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_APP_SHELL_H_
#define XENIA_APP_APP_SHELL_H_

#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "xenia/app/settings_view.h"
#include "xenia/ui/imgui_dialog.h"

namespace xe {
namespace app {

class EmulatorWindow;

// The interface of the main window: the top bar, the recent games, the status
// bar and the settings screen. While a game runs, only the bars are shown, over
// the game, for a moment after the mouse moves.
class AppShell final : public ui::ImGuiDialog {
 public:
  explicit AppShell(EmulatorWindow& emulator_window);

  // Shows the interface if no game is running. To be called when that changes.
  void Refresh();
  // Takes the interface out of the drawer, until it's needed again.
  void Detach();
  bool is_attached() const { return is_attached_; }

  void OnMouseMove(int32_t x, int32_t y);

  void OpenSettings(SettingsView::Page page);
  void CheckKinect();
  void CloseSettings() { settings_.Close(); }
  bool IsSettingsOpen() const { return settings_.is_open(); }
  // Closes the settings and frees the Kinect.
  void PrepareForTitle();

 protected:
  void OnDraw(ImGuiIO& io) override;

 private:
  void Attach();
  bool IsTitleOpen() const;
  void Defer(std::function<void()> function);

  void DrawTopBar(bool in_game);
  void DrawGames();
  void DrawNoGames();
  // The title of a block of games, with buttons for the folder at the right.
  void DrawGamesHeader(const char* title, const std::string& detail,
                       bool has_folder_buttons);
  struct ListedGame {
    std::filesystem::path path;
    std::string name;
    // The path shown.
    std::string file;
    uint32_t title_id = 0;
    // 0 if it hasn't been played.
    std::time_t last_run_time = 0;
  };
  void DrawGameRows(const std::vector<ListedGame>& games);
  // Splits the games between the ones in the games folder and the other ones
  // that have been played, if something changed.
  void UpdateGames();
  void ChooseGamesFolder();
  // Null if the title has no icon.
  ui::ImmediateTexture* GetTitleIcon(uint32_t title_id);
  void DrawStatusBar(bool in_game);

  EmulatorWindow& emulator_window_;
  SettingsView settings_;
  // The base class attaches it.
  bool is_attached_ = true;

  std::vector<ListedGame> folder_games_;
  std::vector<ListedGame> other_games_;
  // What the lists above were made from.
  std::filesystem::path listed_folder_;
  uint32_t listed_library_version_ = UINT32_MAX;
  uint32_t listed_recent_version_ = UINT32_MAX;
  int32_t listed_recent_amount_ = -1;

  // Textures belong to the drawer that made them.
  ui::ImmediateDrawer* title_icons_drawer_ = nullptr;
  std::map<uint32_t, std::unique_ptr<ui::ImmediateTexture>> title_icons_;

  int32_t mouse_x_ = INT32_MIN;
  int32_t mouse_y_ = INT32_MIN;
  std::chrono::steady_clock::time_point hide_time_;
};

}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_APP_SHELL_H_
