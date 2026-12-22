/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/app_shell.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iterator>
#include <vector>

#include "third_party/fmt/include/fmt/chrono.h"
#include "third_party/fmt/include/fmt/format.h"
#include "third_party/imgui/imgui.h"
#include "xenia/app/cvar_access.h"
#include "xenia/app/emulator_window.h"
#include "xenia/app/shell_widgets.h"
#include "xenia/base/cvar.h"
#include "xenia/base/i18n.h"
#include "xenia/base/string.h"
#include "xenia/config.h"
#include "xenia/gpu/graphics_system.h"
#include "xenia/ui/file_picker.h"

DECLARE_path(games_folder);
DECLARE_string(kinect);
DECLARE_int32(draw_resolution_scale_x);
DECLARE_int32(recent_titles_entry_amount);
DECLARE_bool(vsync);
DECLARE_bool(mute);
DECLARE_string(postprocess_antialiasing);
DECLARE_string(postprocess_scaling_and_sharpening);

namespace xe {
namespace app {

using shell::S;

namespace {

constexpr float kTopBarHeight = 56.0f;
constexpr float kStatusBarHeight = 44.0f;
constexpr auto kBarsShownTime = std::chrono::milliseconds(2500);

constexpr ImGuiWindowFlags kBarFlags =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
    ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;

std::string FormatLastRun(std::time_t time) {
  const std::time_t now = std::time(nullptr);
  const std::tm* local = std::localtime(&time);
  if (!local) {
    return "";
  }
  const std::tm then = *local;
  const std::tm today = *std::localtime(&now);
  // Noon, so that a change of daylight saving time doesn't change the day.
  std::tm yesterday_noon = today;
  yesterday_noon.tm_mday -= 1;
  yesterday_noon.tm_hour = 12;
  std::mktime(&yesterday_noon);
  if (then.tm_year == today.tm_year && then.tm_yday == today.tm_yday) {
    return TrFormat("Today, {:%H:%M}", then);
  }
  if (then.tm_year == yesterday_noon.tm_year &&
      then.tm_yday == yesterday_noon.tm_yday) {
    return TrFormat("Yesterday, {:%H:%M}", then);
  }
  return TrFormat("{:%Y-%m-%d %H:%M}", then);
}

void ToggleOption(const char* name) {
  cvar::IConfigVar* variable = cvar_access::Find(name);
  cvar_access::Apply(
      variable, cvar_access::Current(variable) == "true" ? "false" : "true");
}

// To compare paths, that ignore the case on Windows.
std::string PathKey(const std::filesystem::path& path) {
  const std::string key = xe::path_to_utf8(path.lexically_normal());
#if XE_PLATFORM_WIN32
  return xe::utf8::lower_ascii(key);
#else
  return key;
#endif  // XE_PLATFORM_WIN32
}

struct Chip {
  std::string text;
  ImU32 background;
  ImU32 color;
};

bool DrawChip(const char* id, const Chip& chip) {
  shell::ButtonStyle style;
  style.background = chip.background;
  style.text = chip.color;
  shell::PushSmallFont();
  const ImVec2 size(ImGui::CalcTextSize(chip.text.c_str()).x + S(20.0f),
                    S(26.0f));
  const bool pressed =
      shell::FlatButton(id, nullptr, chip.text.c_str(), style, size);
  shell::PopFont();
  ImGui::SameLine(0.0f, S(8.0f));
  return pressed;
}

}  // namespace

AppShell::AppShell(EmulatorWindow& emulator_window)
    : ui::ImGuiDialog(emulator_window.imgui_drawer()),
      emulator_window_(emulator_window),
      settings_(emulator_window) {}

void AppShell::Attach() {
  if (is_attached_) {
    return;
  }
  is_attached_ = true;
  imgui_drawer()->AddDialog(this);
}

void AppShell::Detach() {
  if (!is_attached_) {
    return;
  }
  is_attached_ = false;
  imgui_drawer()->RemoveDialog(this);
}

void AppShell::Refresh() {
  if (!IsTitleOpen() || settings_.is_open()) {
    Attach();
  }
}

bool AppShell::IsTitleOpen() const {
  return emulator_window_.emulator()->is_title_open();
}

void AppShell::Defer(std::function<void()> function) {
  emulator_window_.app_context().CallInUIThreadDeferred(std::move(function));
}

void AppShell::OnMouseMove(int32_t x, int32_t y) {
  // Windows also reports the mouse when only the window changes.
  if (x == mouse_x_ && y == mouse_y_) {
    return;
  }
  const bool is_first = mouse_x_ == INT32_MIN;
  mouse_x_ = x;
  mouse_y_ = y;
  if (is_first || !IsTitleOpen()) {
    return;
  }
  hide_time_ = std::chrono::steady_clock::now() + kBarsShownTime;
  Attach();
}

void AppShell::OpenSettings(SettingsView::Page page) {
  settings_.Open(page);
  Attach();
}

void AppShell::CheckKinect() {
  OpenSettings(SettingsView::Page::kKinect);
  settings_.StartKinectCheck();
}

void AppShell::PrepareForTitle() {
  settings_.Close(true);
  // The title may bring the icon that was missing.
  std::erase_if(title_icons_, [](const auto& icon) { return !icon.second; });
}

ui::ImmediateTexture* AppShell::GetTitleIcon(uint32_t title_id) {
  ui::ImmediateDrawer* drawer = imgui_drawer()->immediate_drawer();
  if (drawer != title_icons_drawer_) {
    title_icons_.clear();
    title_icons_drawer_ = drawer;
  }
  if (!title_id || !drawer) {
    return nullptr;
  }
  const auto it = title_icons_.find(title_id);
  if (it != title_icons_.end()) {
    return it->second.get();
  }
  std::unique_ptr<ui::ImmediateTexture> icon;
  std::ifstream file(emulator_window_.GetTitleIconPath(title_id),
                     std::ios::binary);
  if (file) {
    const std::vector<char> data((std::istreambuf_iterator<char>(file)),
                                 std::istreambuf_iterator<char>());
    icon = imgui_drawer()->LoadImGuiIcon(
        {reinterpret_cast<const uint8_t*>(data.data()), data.size()});
  }
  return title_icons_.emplace(title_id, std::move(icon)).first->second.get();
}

void AppShell::OnDraw(ImGuiIO& io) {
  shell::BeginFrame(imgui_drawer());
  shell::PushTextFont();
  const bool in_game = IsTitleOpen();
  const float top_height = S(kTopBarHeight);
  const float status_height = S(kStatusBarHeight);

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

  if (in_game && !settings_.is_open()) {
    ImGui::PushStyleColor(ImGuiCol_WindowBg, shell::kColorBar);
    bool is_hovered = false;
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, top_height));
    if (ImGui::Begin("##xwk_top_bar", nullptr, kBarFlags)) {
      DrawTopBar(true);
      is_hovered |= ImGui::IsWindowHovered(
          ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    }
    ImGui::End();
    ImGui::SetNextWindowPos(ImVec2(0.0f, io.DisplaySize.y - status_height));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, status_height));
    if (ImGui::Begin("##xwk_status_bar", nullptr, kBarFlags)) {
      DrawStatusBar(true);
      is_hovered |= ImGui::IsWindowHovered(
          ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
    shell::PopFont();
    // Out of the drawer, so that the game is presented without waiting for the
    // user interface. The settings may have been opened above.
    if (!is_hovered && !settings_.is_open() &&
        std::chrono::steady_clock::now() >= hide_time_) {
      Detach();
    }
    return;
  }

  ImGui::PushStyleColor(ImGuiCol_WindowBg,
                        in_game ? IM_COL32(0, 0, 0, 0) : shell::kColorWindow);
  ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
  ImGui::SetNextWindowSize(io.DisplaySize);
  if (ImGui::Begin("##xwk_main", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                       ImGuiWindowFlags_NoSavedSettings |
                       ImGuiWindowFlags_NoBringToFrontOnFocus)) {
    const bool settings_open = settings_.is_open();
    ImGui::BeginDisabled(settings_open);
    // The settings dim all of it instead.
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.0f);
    if (!in_game) {
      ImDrawList* draw_list = ImGui::GetWindowDrawList();
      draw_list->AddRectFilled(ImVec2(0.0f, 0.0f),
                               ImVec2(io.DisplaySize.x, top_height),
                               shell::kColorBar);
      draw_list->AddRectFilled(ImVec2(0.0f, io.DisplaySize.y - status_height),
                               io.DisplaySize, shell::kColorBar);
      DrawTopBar(false);
      ImGui::SetCursorPos(ImVec2(0.0f, top_height));
      ImGui::BeginChild(
          "##recent",
          ImVec2(io.DisplaySize.x,
                 std::max(1.0f, io.DisplaySize.y - top_height - status_height)),
          ImGuiChildFlags_NavFlattened);
      DrawGames();
      ImGui::EndChild();
      ImGui::SetCursorPos(ImVec2(0.0f, io.DisplaySize.y - status_height));
      DrawStatusBar(false);
    }
    ImGui::PopStyleVar();
    ImGui::EndDisabled();

    if (settings_open) {
      // Covers the whole window, so nothing under it takes the mouse.
      ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
      ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(6, 7, 9, 173));
      ImGui::BeginChild("##settings", io.DisplaySize,
                        ImGuiChildFlags_NavFlattened);
      ImGui::PopStyleColor();
      settings_.Draw();
      ImGui::EndChild();
    }
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(4);
  shell::PopFont();
}

void AppShell::DrawTopBar(bool in_game) {
  const float height = S(kTopBarHeight);
  const float button_height = S(36.0f);
  const float button_y = std::floor((height - button_height) * 0.5f);
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  ImDrawList* draw_list = ImGui::GetWindowDrawList();

  // The icon of XWK: a lens.
  const float icon_size = S(26.0f);
  const ImVec2 icon_min(origin.x + S(20.0f),
                        origin.y + (height - icon_size) * 0.5f);
  const ImVec2 icon_center(icon_min.x + icon_size * 0.5f,
                           icon_min.y + icon_size * 0.5f);
  draw_list->AddRectFilled(
      icon_min, ImVec2(icon_min.x + icon_size, icon_min.y + icon_size),
      IM_COL32(0x1B, 0x3F, 0x8F, 0xFF), S(7.0f));
  draw_list->AddCircle(icon_center, S(7.0f), IM_COL32_WHITE, 0, S(2.5f));
  draw_list->AddCircleFilled(icon_center, S(2.5f), shell::kColorAccent);

  shell::PushTitleFont(17.0f);
  const float name_x = icon_min.x + icon_size + S(12.0f);
  draw_list->AddText(
      ImVec2(name_x, origin.y + (height - ImGui::GetTextLineHeight()) * 0.5f),
      shell::kColorText, "XWK");
  float x = name_x - origin.x + ImGui::CalcTextSize("XWK").x + S(16.0f);
  shell::PopFont();

  shell::ButtonStyle style;
  auto button = [&](const char* id, const char* icon, const char* text) {
    const ImVec2 size(shell::FlatButtonSize(icon, text).x, button_height);
    ImGui::SetCursorPos(ImVec2(x, button_y));
    x += size.x + S(6.0f);
    return shell::FlatButton(id, icon, text, style, size);
  };

  // The right side first, to know the space left for the name of the game.
  const float left_x = x;
  shell::ButtonStyle settings_style;
  settings_style.background = shell::kColorControl;
  const ImVec2 settings_size(
      shell::FlatButtonSize(shell::kIconSettings, Tr("Settings")).x,
      button_height);
  const float settings_x = ImGui::GetWindowWidth() - S(12.0f) - settings_size.x;
  ImGui::SetCursorPos(ImVec2(settings_x, button_y));
  if (shell::FlatButton("##settings_button", shell::kIconSettings,
                        Tr("Settings"), settings_style, settings_size)) {
    settings_.Open(SettingsView::Page::kGeneral);
  }
  x = settings_x - S(6.0f) -
      shell::FlatButtonSize(shell::kIconFullscreen, nullptr).x;
  const float right_x = x;
  if (button("##fullscreen", shell::kIconFullscreen, nullptr)) {
    Defer([this] { emulator_window_.ToggleFullscreen(); });
  }
  shell::ItemTooltip(Tr("Full screen (F11)"));

  x = left_x;
  if (!in_game) {
    ImGui::BeginDisabled(!emulator_window_.emulator_initialized_);
    if (button("##open", shell::kIconFolder, Tr("Open game"))) {
      Defer([this] { emulator_window_.FileOpen(); });
    }
    ImGui::EndDisabled();
    return;
  }

  const float buttons_width =
      shell::FlatButtonSize(shell::kIconStop, Tr("Stop game")).x +
      shell::FlatButtonSize(shell::kIconCamera, Tr("Screenshot")).x + S(12.0f);
  const std::string& name = emulator_window_.emulator()->title_name();
  const float name_width =
      std::min(ImGui::CalcTextSize(name.c_str()).x,
               std::max(0.0f, right_x - left_x - buttons_width - S(24.0f)));
  shell::DrawTextAt(
      draw_list,
      ImVec2(origin.x + x,
             origin.y + (height - ImGui::GetTextLineHeight()) * 0.5f),
      shell::kColorTextSoft, name, name_width + 1.0f);
  x += name_width + S(12.0f);
  if (button("##stop", shell::kIconStop, Tr("Stop game"))) {
    Defer([this] { emulator_window_.FileClose(); });
  }
  if (button("##screenshot", shell::kIconCamera, Tr("Screenshot"))) {
    Defer([this] { emulator_window_.TakeScreenshot(); });
  }
}

void AppShell::UpdateGames() {
  const GameLibrary& library = emulator_window_.game_library_;
  const uint32_t library_version = library.version();
  if (library_version == listed_library_version_ &&
      emulator_window_.recent_titles_version_ == listed_recent_version_ &&
      cvars::recent_titles_entry_amount == listed_recent_amount_ &&
      cvars::games_folder == listed_folder_) {
    return;
  }
  listed_library_version_ = library_version;
  listed_recent_version_ = emulator_window_.recent_titles_version_;
  listed_recent_amount_ = cvars::recent_titles_entry_amount;
  listed_folder_ = cvars::games_folder;
  // The icons that were missing may have been read.
  std::erase_if(title_icons_, [](const auto& icon) { return !icon.second; });

  const std::string folder_key =
      listed_folder_.empty() ? "" : PathKey(listed_folder_ / "");
  const auto folder_file = [this](const std::filesystem::path& path) {
    const std::filesystem::path relative =
        path.lexically_relative(listed_folder_);
    return xe::path_to_utf8(relative.empty() ? path : relative);
  };

  folder_games_.clear();
  other_games_.clear();
  std::map<std::string, size_t> folder_indices;
  for (const GameLibrary::Game& game : library.games()) {
    folder_indices.emplace(PathKey(game.path), folder_games_.size());
    folder_games_.push_back(
        {game.path, game.name, folder_file(game.path), game.title_id, 0});
  }

  const std::vector<RecentTitleEntry>& titles =
      emulator_window_.recently_launched_titles_;
  const size_t count = std::min(
      titles.size(), size_t(std::max(cvars::recent_titles_entry_amount, 0)));
  for (size_t i = 0; i < count; ++i) {
    const RecentTitleEntry& title = titles[i];
    const std::string key = PathKey(title.path_to_file);
    const auto it = folder_indices.find(key);
    if (it != folder_indices.end()) {
      folder_games_[it->second].last_run_time = title.last_run_time;
      continue;
    }
    ListedGame game = {title.path_to_file,
                       title.title_name.empty()
                           ? xe::path_to_utf8(title.path_to_file.filename())
                           : title.title_name,
                       xe::path_to_utf8(title.path_to_file), title.title_id,
                       title.last_run_time};
    // In the folder, but of a kind of file that isn't searched, or not found
    // yet.
    if (!folder_key.empty() && key.starts_with(folder_key)) {
      game.file = folder_file(game.path);
      folder_games_.push_back(std::move(game));
    } else {
      other_games_.push_back(std::move(game));
    }
  }
  // The last played first, then the others by name.
  std::ranges::stable_sort(
      folder_games_, [](const ListedGame& a, const ListedGame& b) {
        if (a.last_run_time != b.last_run_time) {
          return a.last_run_time > b.last_run_time;
        }
        return xe::utf8::lower_ascii(a.name) < xe::utf8::lower_ascii(b.name);
      });
}

void AppShell::ChooseGamesFolder() {
  auto file_picker = ui::FilePicker::Create();
  file_picker->set_mode(ui::FilePicker::Mode::kOpen);
  file_picker->set_type(ui::FilePicker::Type::kDirectory);
  file_picker->set_multi_selection(false);
  file_picker->set_title(Tr("Games folder"));
  if (!file_picker->Show(emulator_window_.window())) {
    return;
  }
  const auto folders = file_picker->selected_files();
  if (folders.empty()) {
    return;
  }
  cvar_access::Apply(cvar_access::Find("games_folder"),
                     xe::path_to_utf8(folders.front()));
  config::SaveConfig();
  emulator_window_.game_library_.Refresh();
}

void AppShell::DrawGames() {
  UpdateGames();
  const GameLibrary& library = emulator_window_.game_library_;

  if (listed_folder_.empty()) {
    if (other_games_.empty()) {
      DrawNoGames();
      return;
    }
    DrawGamesHeader(Tr("Recent games"), "", true);
    DrawGameRows(other_games_);
    return;
  }

  std::string detail = xe::path_to_utf8(listed_folder_);
  if (library.is_reading()) {
    const uint32_t found = library.found_count();
    detail = found ? TrFormat("Reading {} of {}...",
                              std::min(library.read_count() + 1, found), found)
                   : std::string(Tr("Reading the folder..."));
  }
  DrawGamesHeader(Tr("Games"), detail, true);
  if (!folder_games_.empty()) {
    DrawGameRows(folder_games_);
  } else if (!library.is_reading()) {
    ImGui::SetCursorPosX(S(20.0f));
    ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - S(20.0f));
    ImGui::TextDisabled(
        "%s", library.is_folder_missing()
                  ? Tr("This folder wasn't found.")
                  : Tr("No games in this folder. XWK looks for .iso and .zar "
                       "files, and for folders with a default.xex."));
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(1.0f, S(12.0f)));
  }
  if (!other_games_.empty()) {
    ImGui::PushID("other");
    DrawGamesHeader(Tr("Outside the folder"), "", false);
    DrawGameRows(other_games_);
    ImGui::PopID();
  }
}

void AppShell::DrawNoGames() {
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const ImVec2 available = ImGui::GetContentRegionAvail();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const float width = available.x;
  const float icon_size = S(56.0f);
  float y = std::max(S(20.0f), available.y * 0.5f - S(110.0f));
  shell::DrawIcon(draw_list, shell::kIconPlayer,
                  ImVec2(origin.x + (width - icon_size) * 0.5f, origin.y + y),
                  icon_size, shell::kColorAccent);
  y += icon_size + S(14.0f);
  auto centered = [&](const char* text, ImU32 color) {
    draw_list->AddText(
        ImVec2(origin.x + (width - ImGui::CalcTextSize(text).x) * 0.5f,
               origin.y + y),
        color, text);
    y += ImGui::GetTextLineHeight() + S(6.0f);
  };
  shell::PushTitleFont(20.0f);
  centered(Tr("No games yet"), shell::kColorText);
  shell::PopFont();
  centered(Tr("Choose the folder with your games, or open or drop a file."),
           shell::kColorTextSoft);

  shell::ButtonStyle folder_style;
  folder_style.background = shell::kColorAccent;
  folder_style.hover = shell::kColorAccent;
  folder_style.text = shell::kColorOnAccent;
  folder_style.bold = true;
  shell::ButtonStyle open_style;
  open_style.background = shell::kColorControl;
  const float gap = S(10.0f);
  const float height = S(40.0f);
  const char* const folder_text = Tr("Choose games folder");
  const char* const open_text = Tr("Open game");
  // The first one is bold, so wider.
  const float folder_width =
      shell::FlatButtonSize(nullptr, folder_text).x + S(40.0f);
  const float open_width =
      shell::FlatButtonSize(nullptr, open_text).x + S(24.0f);
  ImGui::SetCursorPos(
      ImVec2(std::max(0.0f, (width - folder_width - gap - open_width) * 0.5f),
             y + S(12.0f)));
  ImGui::BeginDisabled(!emulator_window_.emulator_initialized_);
  if (shell::FlatButton("##choose_first", nullptr, folder_text, folder_style,
                        ImVec2(folder_width, height))) {
    Defer([this] { ChooseGamesFolder(); });
  }
  ImGui::SameLine(0.0f, gap);
  if (shell::FlatButton("##open_first", nullptr, open_text, open_style,
                        ImVec2(open_width, height))) {
    Defer([this] { emulator_window_.FileOpen(); });
  }
  ImGui::EndDisabled();
}

void AppShell::DrawGamesHeader(const char* title, const std::string& detail,
                               bool has_folder_buttons) {
  const float margin = S(20.0f);
  const float height = S(34.0f);
  const float y = ImGui::GetCursorPosY() + S(14.0f);
  const float width = ImGui::GetContentRegionAvail().x;
  ImGui::SetCursorPos(ImVec2(0.0f, y));
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  ImDrawList* draw_list = ImGui::GetWindowDrawList();

  float right = width - margin;
  if (has_folder_buttons) {
    const bool has_folder = !listed_folder_.empty();
    const char* const text =
        has_folder ? Tr("Change folder") : Tr("Choose games folder");
    shell::ButtonStyle style;
    style.background = shell::kColorControl;
    const ImVec2 size(shell::FlatButtonSize(shell::kIconFolder, text).x,
                      height);
    ImGui::BeginDisabled(!emulator_window_.emulator_initialized_);
    right -= size.x;
    ImGui::SetCursorPos(ImVec2(right, y));
    if (shell::FlatButton("##folder", shell::kIconFolder, text, style, size)) {
      Defer([this] { ChooseGamesFolder(); });
    }
    if (has_folder) {
      right -= height + S(8.0f);
      ImGui::SetCursorPos(ImVec2(right, y));
      ImGui::BeginDisabled(emulator_window_.game_library_.is_reading());
      if (shell::FlatButton("##refresh", shell::kIconRefresh, nullptr, style,
                            ImVec2(height, height))) {
        Defer([this] { emulator_window_.game_library_.Refresh(); });
      }
      ImGui::EndDisabled();
      shell::ItemTooltip(Tr("Look for new games"));
    }
    ImGui::EndDisabled();
  }

  shell::PushTitleFont(17.0f);
  const float title_width = ImGui::CalcTextSize(title).x;
  draw_list->AddText(
      ImVec2(origin.x + margin,
             origin.y + (height - ImGui::GetTextLineHeight()) * 0.5f),
      shell::kColorText, title);
  shell::PopFont();
  const float detail_x = margin + title_width + S(14.0f);
  shell::PushSmallFont();
  shell::DrawTextAt(
      draw_list,
      ImVec2(origin.x + detail_x,
             origin.y + (height - ImGui::GetTextLineHeight()) * 0.5f + S(1.0f)),
      shell::kColorTextSoft, detail, right - detail_x - S(14.0f));
  shell::PopFont();
  ImGui::SetCursorPos(ImVec2(0.0f, y + height + S(10.0f)));
}

void AppShell::DrawGameRows(const std::vector<ListedGame>& games) {
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const float width = ImGui::GetContentRegionAvail().x;
  const float margin = S(20.0f);
  const float time_width = S(160.0f);
  const float name_width = std::floor((width - margin * 2.0f) * 0.42f);
  const float path_x = margin + name_width;
  const float time_x = width - margin - time_width;

  shell::PushSmallFont();
  const ImVec2 header = ImGui::GetCursorScreenPos();
  const float left = ImGui::GetWindowPos().x;
  draw_list->AddText(ImVec2(left + margin, header.y), shell::kColorTextSoft,
                     Tr("Name"));
  draw_list->AddText(ImVec2(left + path_x, header.y), shell::kColorTextSoft,
                     Tr("File"));
  draw_list->AddText(ImVec2(left + time_x, header.y), shell::kColorTextSoft,
                     Tr("Last played"));
  ImGui::Dummy(ImVec2(1.0f, ImGui::GetTextLineHeight() + S(8.0f)));
  shell::PopFont();

  const float row_height = S(68.0f);
  const float text_offset = (row_height - ImGui::GetTextLineHeight()) * 0.5f;
  ImGui::BeginDisabled(!emulator_window_.emulator_initialized_);
  for (size_t i = 0; i < games.size(); ++i) {
    const ListedGame& game = games[i];
    ImGui::PushID(int(i));
    ImGui::SetCursorPosX(0.0f);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##title", ImVec2(width, row_height),
                               ImGuiButtonFlags_EnableNav)) {
      Defer([this, path = game.path] { emulator_window_.RunTitle(path); });
    }
    if (ImGui::IsItemHovered()) {
      draw_list->AddRectFilled(min, ImVec2(min.x + width, min.y + row_height),
                               shell::kColorSidebar);
    }
    draw_list->AddLine(min, ImVec2(min.x + width, min.y), shell::kColorDivider);

    const float tile = S(44.0f);
    const ImVec2 tile_min(min.x + margin, min.y + (row_height - tile) * 0.5f);
    const ImVec2 tile_max(tile_min.x + tile, tile_min.y + tile);
    if (ui::ImmediateTexture* icon = GetTitleIcon(game.title_id)) {
      draw_list->AddImageRounded(reinterpret_cast<ImTextureID>(icon), tile_min,
                                 tile_max, ImVec2(0.0f, 0.0f),
                                 ImVec2(1.0f, 1.0f), IM_COL32_WHITE, S(8.0f));
    } else {
      draw_list->AddRectFilled(tile_min, tile_max, shell::kColorControl,
                               S(8.0f));
      const float icon_size = S(22.0f);
      shell::DrawIcon(draw_list, shell::kIconPlayer,
                      ImVec2(tile_min.x + (tile - icon_size) * 0.5f,
                             tile_min.y + (tile - icon_size) * 0.5f),
                      icon_size, IM_COL32(0x7C, 0xC8, 0xF2, 0xFF));
    }

    const float name_x = margin + tile + S(14.0f);
    shell::DrawTextAt(draw_list, ImVec2(min.x + name_x, min.y + text_offset),
                      shell::kColorText, game.name, path_x - name_x - S(12.0f));
    shell::DrawTextAt(draw_list, ImVec2(min.x + path_x, min.y + text_offset),
                      shell::kColorTextSoft, game.file,
                      time_x - path_x - S(12.0f));
    shell::DrawTextAt(draw_list, ImVec2(min.x + time_x, min.y + text_offset),
                      shell::kColorTextSoft,
                      game.last_run_time ? FormatLastRun(game.last_run_time)
                                         : std::string(Tr("Never")),
                      time_width);
    ImGui::PopID();
  }
  ImGui::EndDisabled();
  ImGui::Dummy(ImVec2(1.0f, S(12.0f)));
}

void AppShell::DrawStatusBar(bool in_game) {
  const ImVec2 origin = ImGui::GetCursorPos();
  ImGui::SetCursorPos(
      ImVec2(S(20.0f),
             origin.y + std::floor((S(kStatusBarHeight) - S(26.0f)) * 0.5f)));
  const ImVec2 bar_min(ImGui::GetWindowPos().x,
                       ImGui::GetWindowPos().y + origin.y);

  constexpr ImU32 kOffBackground = IM_COL32(0x26, 0x28, 0x2E, 0xFF);
  constexpr ImU32 kOffText = shell::kColorTextSoft;
  bool changed = false;

  Chip kinect{"Kinect", IM_COL32(0x14, 0x38, 0x4C, 0xFF),
              IM_COL32(0x8D, 0xD3, 0xFA, 0xFF)};
  if (cvars::kinect == "idle") {
    kinect.text = Tr("Emulated player");
  } else if (cvars::kinect == "empty") {
    kinect.text = Tr("Kinect: nobody");
  } else if (cvars::kinect == "off") {
    kinect = {Tr("Kinect off"), kOffBackground, kOffText};
  }
  if (DrawChip("##kinect", kinect)) {
    settings_.Open(SettingsView::Page::kKinect);
  }

  gpu::GraphicsSystem* graphics_system =
      emulator_window_.emulator()->graphics_system();
  if (graphics_system) {
    // Without the details of the backend.
    const std::string name = graphics_system->name();
    if (DrawChip("##gpu", {name.substr(0, name.find(" - ")),
                           IM_COL32(0x3A, 0x20, 0x30, 0xFF),
                           IM_COL32(0xF7, 0xA3, 0xC4, 0xFF)})) {
      settings_.Open(SettingsView::Page::kGraphics);
    }
  }
  if (DrawChip("##scale",
               {fmt::format("{}x", std::max(cvars::draw_resolution_scale_x, 1)),
                IM_COL32(0x38, 0x30, 0x1A, 0xFF),
                IM_COL32(0xEC, 0xC8, 0x73, 0xFF)})) {
    settings_.Open(SettingsView::Page::kGraphics);
  }

  if (DrawChip("##vsync",
               cvars::vsync ? Chip{"VSync", IM_COL32(0x1D, 0x3A, 0x2C, 0xFF),
                                   IM_COL32(0x8F, 0xDC, 0xB0, 0xFF)}
                            : Chip{Tr("No VSync"), kOffBackground, kOffText})) {
    ToggleOption("vsync");
    changed = true;
  }

  const std::string& scaling = cvars::postprocess_scaling_and_sharpening;
  Chip scaling_chip{Tr("Bilinear"), kOffBackground, kOffText};
  if (scaling == "fsr" || scaling == "cas") {
    scaling_chip = {scaling == "fsr" ? "FSR 1.0" : "CAS",
                    IM_COL32(0x2D, 0x28, 0x46, 0xFF),
                    IM_COL32(0xC3, 0xB2, 0xFA, 0xFF)};
  }
  if (DrawChip("##scaling", scaling_chip)) {
    emulator_window_.CycleScalingEffect();
    changed = true;
  }

  const std::string& antialiasing = cvars::postprocess_antialiasing;
  Chip antialiasing_chip{Tr("No FXAA"), kOffBackground, kOffText};
  if (antialiasing == "fxaa" || antialiasing == "fxaa_extreme") {
    antialiasing_chip = {antialiasing == "fxaa" ? "FXAA" : Tr("FXAA extreme"),
                         IM_COL32(0x16, 0x3A, 0x3B, 0xFF),
                         IM_COL32(0x86, 0xDA, 0xDB, 0xFF)};
  }
  if (DrawChip("##antialiasing", antialiasing_chip)) {
    emulator_window_.CycleAntialiasing();
    changed = true;
  }

  if (DrawChip("##sound",
               cvars::mute
                   ? Chip{Tr("Muted"), kOffBackground, kOffText}
                   : Chip{Tr("Sound on"), IM_COL32(0x3A, 0x24, 0x42, 0xFF),
                          IM_COL32(0xE0, 0xA9, 0xF2, 0xFF)})) {
    ToggleOption("mute");
    changed = true;
  }

  if (changed) {
    config::SaveConfig();
  }

  if (in_game && graphics_system) {
    shell::PushSmallFont();
    const std::string text =
        fmt::format("{:.1f} FPS", graphics_system->GetFramesPerSecond());
    const float text_x = ImGui::GetWindowWidth() - S(20.0f) -
                         ImGui::CalcTextSize(text.c_str()).x;
    // Not over the chips in a narrow window.
    if (text_x > ImGui::GetCursorPosX()) {
      ImGui::GetWindowDrawList()->AddText(
          ImVec2(bar_min.x + text_x,
                 bar_min.y +
                     (S(kStatusBarHeight) - ImGui::GetTextLineHeight()) * 0.5f),
          shell::kColorTextSoft, text.c_str());
    }
    shell::PopFont();
  }
}

}  // namespace app
}  // namespace xe
