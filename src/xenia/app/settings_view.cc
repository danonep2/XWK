/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/settings_view.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string_view>

#include "third_party/fmt/include/fmt/format.h"
#include "xenia/app/cvar_access.h"
#include "xenia/app/emulator_window.h"
#include "xenia/app/shell_widgets.h"
#include "xenia/apu/audio_media_player.h"
#include "xenia/base/clock.h"
#include "xenia/base/cvar.h"
#include "xenia/base/debugging.h"
#include "xenia/base/i18n.h"
#include "xenia/base/project_urls.h"
#include "xenia/base/string.h"
#include "xenia/base/string_util.h"
#include "xenia/base/system.h"
#include "xenia/config.h"
#include "xenia/kernel/kinect/nui_hle.h"
#include "xenia/kernel/xam/profile_manager.h"
#include "xenia/kernel/xam/xam_state.h"
#include "xenia/ui/file_picker.h"

#include "version.h"

DECLARE_bool(guide_button);
DECLARE_string(ui_language);

namespace xe {
namespace app {

using shell::S;

namespace {

constexpr float kDesignWidth = 1040.0f;
constexpr float kDesignHeight = 700.0f;
constexpr float kSidebarWidth = 226.0f;
constexpr float kPageMargin = 28.0f;
constexpr float kCardPadding = 16.0f;
constexpr float kCardRounding = 10.0f;
constexpr float kFieldWidth = 200.0f;
constexpr float kSliderWidth = 230.0f;
constexpr float kKeyWidth = 96.0f;

constexpr const char* kResetPopup = "###reset";

// Not in the settings screen: options that only work in the command line
// (they are read before the config file), and data that isn't an option.
constexpr std::string_view kHiddenVariables[] = {
    "defaults_date",
    "enable_console",
    "log_file",
    "log_to_debugprint",
    "log_to_stdout",
    "create_profile",
    "headless",
    "kinect_dump_image",
    "press",
    "logged_profile_slot_0_xuid",
    "logged_profile_slot_1_xuid",
    "logged_profile_slot_2_xuid",
    "logged_profile_slot_3_xuid",
    // The speed in the Diagnostics page is only for the session.
    "time_scalar",
};

constexpr const char* kTrue = "true";
constexpr const char* kFalse = "false";

std::string BoolText(bool value) { return value ? kTrue : kFalse; }

// For the search: in lower case, and without the accents of Latin letters, so
// that "audio" finds "\u00C1udio".
std::string FoldText(const std::string& text) {
  // U+00C0 to U+00FF.
  constexpr char kLetters[] =
      "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
  std::string folded;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\xC3' && i + 1 < text.size()) {
      folded += kLetters[uint8_t(text[++i]) & 0x3F];
    } else {
      folded += text[i];
    }
  }
  return xe::utf8::lower_ascii(folded);
}

bool ContainsText(const std::string& text, const std::string& folded_filter) {
  return FoldText(text).find(folded_filter) != std::string::npos;
}

std::string FirstLine(const std::string& text) {
  return text.substr(0, text.find('\n'));
}

double ParseNumber(const std::string& text) {
  return xe::string_util::from_string<double>(text);
}

}  // namespace

SettingsView::SettingsView(EmulatorWindow& emulator_window)
    : emulator_window_(emulator_window),
      kinect_check_(emulator_window.imgui_drawer()) {
  BuildPages();
}

SettingsView::~SettingsView() = default;

void SettingsView::Open(Page page) {
  if (!is_open_) {
    is_open_ = true;
    search_.clear();
    LoadConsoleSettings();
  }
  SelectPage(page);
}

void SettingsView::Close(bool wait_for_kinect) {
  kinect_check_.Stop(wait_for_kinect);
  if (!is_open_) {
    return;
  }
  is_open_ = false;
  edited_id_ = 0;
  config::SaveConfig();
  save_pending_ = false;
}

void SettingsView::StartKinectCheck() {
  if (!IsTitleOpen()) {
    kinect_check_.Start();
  }
}

void SettingsView::SelectPage(Page page) {
  if (page != Page::kKinect) {
    kinect_check_.Stop(false);
  }
  current_page_ = page;
  scroll_to_top_ = true;
}

bool SettingsView::IsTitleOpen() const {
  return emulator_window_.emulator()->is_title_open();
}

void SettingsView::Defer(std::function<void()> function) {
  emulator_window_.app_context().CallInUIThreadDeferred(std::move(function));
}

// Values

void SettingsView::LoadConsoleSettings() {
  if (auto* kernel_state = emulator_window_.emulator()->kernel_state()) {
    console_settings_ = *kernel_state->xconfig()->GetXConfig();
  }
}

void SettingsView::SaveConsoleSettings() {
  if (auto* kernel_state = emulator_window_.emulator()->kernel_state()) {
    kernel_state->xconfig()->WriteXConfig(&console_settings_);
  }
}

std::string SettingsView::GetValue(const Row& row) const {
  if (row.get) {
    return row.get();
  }
  cvar::IConfigVar* variable = cvar_access::Find(row.variable);
  if (!variable) {
    return "";
  }
  return row.applies == Applies::kNextStart ? cvar_access::Stored(variable)
                                            : cvar_access::Current(variable);
}

void SettingsView::SetValue(const Row& row, const std::string& value) {
  if (row.set) {
    row.set(value);
  } else {
    for (const std::string& name : {row.variable, row.twin_variable}) {
      cvar::IConfigVar* variable =
          name.empty() ? nullptr : cvar_access::Find(name);
      if (!variable) {
        continue;
      }
      if (row.applies == Applies::kNextStart) {
        const std::string old_value = cvar_access::Stored(variable);
        if (cvar_access::Store(variable, value)) {
          NoteRestart(name, old_value);
        }
      } else {
        cvar_access::Apply(variable, value);
      }
    }
    save_pending_ = true;
  }
  if (row.changed) {
    row.changed();
  }
}

void SettingsView::NoteRestart(const std::string& variable,
                               const std::string& old_value) {
  start_values_.emplace(variable, old_value);
  if (cvar_access::Stored(cvar_access::Find(variable)) ==
      start_values_[variable]) {
    start_values_.erase(variable);
  }
}

void SettingsView::ResetPage(Page reset_page) {
  if (reset_page == Page::kConsole && !IsTitleOpen()) {
    if (auto* kernel_state = emulator_window_.emulator()->kernel_state()) {
      kernel_state->xconfig()->SetDefaults();
      LoadConsoleSettings();
      SaveConsoleSettings();
    }
  }
  for (const Section& section : page(reset_page).sections) {
    for (const Row& row : section.rows) {
      cvar::IConfigVar* variable = cvar_access::Find(row.variable);
      if (variable && GetValue(row) != cvar_access::Default(variable)) {
        SetValue(row, cvar_access::Default(variable));
      }
    }
  }
}

void SettingsView::BrowsePath(const Row& row) {
  auto file_picker = ui::FilePicker::Create();
  file_picker->set_mode(ui::FilePicker::Mode::kOpen);
  file_picker->set_type(row.folder ? ui::FilePicker::Type::kDirectory
                                   : ui::FilePicker::Type::kFile);
  file_picker->set_multi_selection(false);
  file_picker->set_title(row.label);
  file_picker->set_extensions({{Tr("All Files (*.*)"), "*.*"}});
  if (!file_picker->Show(emulator_window_.window())) {
    return;
  }
  const auto files = file_picker->selected_files();
  if (!files.empty()) {
    SetValue(row, xe::path_to_utf8(files.front()));
  }
}

// Content of the pages

SettingsView::Row SettingsView::MakeRow(RowKind kind, std::string label,
                                        std::string description,
                                        std::string variable, Applies applies) {
  Row row;
  row.kind = kind;
  row.label = std::move(label);
  row.description = std::move(description);
  row.variable = std::move(variable);
  row.applies = applies;
  return row;
}

SettingsView::Row SettingsView::SwitchRow(std::string label,
                                          std::string description,
                                          std::string variable,
                                          Applies applies) {
  return MakeRow(RowKind::kSwitch, std::move(label), std::move(description),
                 std::move(variable), applies);
}

SettingsView::Row SettingsView::ChoiceRow(std::string label,
                                          std::string description,
                                          std::string variable,
                                          std::vector<Option> options,
                                          Applies applies) {
  Row row = MakeRow(RowKind::kChoice, std::move(label), std::move(description),
                    std::move(variable), applies);
  row.options = std::move(options);
  return row;
}

SettingsView::Row SettingsView::SliderRow(std::string label,
                                          std::string description,
                                          std::string variable, double minimum,
                                          double maximum, std::string format,
                                          bool whole, Applies applies) {
  Row row = MakeRow(RowKind::kSlider, std::move(label), std::move(description),
                    std::move(variable), applies);
  row.minimum = minimum;
  row.maximum = maximum;
  row.format = std::move(format);
  row.whole = whole;
  return row;
}

SettingsView::Row SettingsView::TextRow(std::string label,
                                        std::string description,
                                        std::string variable, std::string hint,
                                        Applies applies) {
  Row row = MakeRow(RowKind::kText, std::move(label), std::move(description),
                    std::move(variable), applies);
  row.hint = std::move(hint);
  return row;
}

SettingsView::Row SettingsView::PathRow(std::string label,
                                        std::string description,
                                        std::string variable, bool folder,
                                        std::string hint, Applies applies) {
  Row row = MakeRow(RowKind::kPath, std::move(label), std::move(description),
                    std::move(variable), applies);
  row.folder = folder;
  row.hint = std::move(hint);
  return row;
}

SettingsView::Row SettingsView::ButtonRow(std::string label,
                                          std::string description,
                                          std::string text,
                                          std::function<void()> action) {
  Row row = MakeRow(RowKind::kButton, std::move(label), std::move(description),
                    "", Applies::kNow);
  row.text = std::move(text);
  row.action = std::move(action);
  return row;
}

SettingsView::Row SettingsView::KeyRow(std::string label, std::string key,
                                       std::string variable) {
  const Applies applies =
      variable.empty() ? Applies::kNow : Applies::kNextStart;
  Row row = MakeRow(RowKind::kKey, std::move(label), "", std::move(variable),
                    applies);
  row.text = std::move(key);
  return row;
}

template <typename T>
SettingsView::Row SettingsView::FlagRow(std::string label,
                                        std::string description,
                                        xe::be<T>& field, uint32_t flag) {
  Row row = SwitchRow(std::move(label), std::move(description), "",
                      Applies::kWhenStopped);
  row.get = [&field, flag] { return BoolText((field.get() & T(flag)) != 0); };
  row.set = [this, &field, flag](const std::string& value) {
    field = value == kTrue ? T(field.get() | T(flag))
                           : T(field.get() & T(~T(flag)));
    SaveConsoleSettings();
  };
  return row;
}

template <typename T>
SettingsView::Row SettingsView::FieldRow(std::string label, xe::be<T>& field,
                                         std::vector<Option> options) {
  Row row = ChoiceRow(std::move(label), "", "", std::move(options),
                      Applies::kWhenStopped);
  row.get = [&field] { return fmt::format("{}", uint64_t(field.get())); };
  row.set = [this, &field](const std::string& value) {
    field = T(xe::string_util::from_string<uint64_t>(value));
    SaveConsoleSettings();
  };
  return row;
}

template <size_t kSize>
SettingsView::Row SettingsView::BytesRow(std::string label,
                                         std::array<uint8_t, kSize>& bytes) {
  Row row = TextRow(std::move(label), TrMark("Hexadecimal"), "", "",
                    Applies::kWhenStopped);
  row.get = [&bytes] {
    std::string text;
    for (const uint8_t byte : bytes) {
      text += fmt::format("{}{:02X}", text.empty() ? "" : " ", byte);
    }
    return text;
  };
  row.set = [this, &bytes](const std::string& value) {
    std::string digits;
    for (const char character : value) {
      if (std::isxdigit(static_cast<unsigned char>(character))) {
        digits += character;
      } else if (character != ' ' && character != ':' && character != '-') {
        return;
      }
    }
    if (digits.size() != kSize * 2) {
      return;
    }
    for (size_t i = 0; i < kSize; ++i) {
      bytes[i] =
          xe::string_util::from_string<uint8_t>(digits.substr(i * 2, 2), true);
    }
    SaveConsoleSettings();
  };
  return row;
}

// The texts between these marks are translated by TranslatePages.
// i18n-begin

void SettingsView::BuildPages() {
  pages_ = {
      {"General", shell::kIconSettings, {}},
      {"Kinect", shell::kIconKinect, {}},
      {"Graphics", shell::kIconDisplay, {}},
      {"Audio", shell::kIconAudio, {}},
      {"Controls", shell::kIconController, {}},
      {"Shortcuts", shell::kIconKeyboard, {}},
      {"Console", shell::kIconConsole, {}},
      {"Profiles and content", shell::kIconProfile, {}},
      {"Diagnostics", shell::kIconBug, {}},
      {"All options", shell::kIconList, {}},
      {"Help and about", shell::kIconInfo, {}},
  };
  assert_true(pages_.size() == size_t(Page::kCount));
  BuildGeneral();
  BuildKinect();
  BuildGraphics();
  BuildAudio();
  BuildControls();
  BuildShortcuts();
  BuildConsole();
  BuildContent();
  BuildDiagnostics();
  BuildHelp();
  // Options that don't exist on this platform.
  for (PageContent& content : pages_) {
    for (Section& section : content.sections) {
      std::erase_if(section.rows, [](const Row& row) {
        return !row.variable.empty() && !cvar_access::Find(row.variable);
      });
    }
    std::erase_if(content.sections,
                  [](const Section& section) { return section.rows.empty(); });
  }
  TranslatePages();
  // Not translated: the names and descriptions in the config file.
  BuildAllOptions();
}

void SettingsView::TranslatePages() {
  const auto translate = [](std::string& text) { text = Tr(text.c_str()); };
  for (PageContent& content : pages_) {
    content.name = Tr(content.name);
    for (Section& section : content.sections) {
      translate(section.title);
      for (Row& row : section.rows) {
        translate(row.label);
        translate(row.description);
        translate(row.text);
        translate(row.hint);
        // The names of the languages are always in the language itself.
        if (row.variable != "ui_language") {
          for (Option& option : row.options) {
            translate(option.label);
          }
        }
      }
    }
  }
}

void SettingsView::BuildGeneral() {
  Row language = ChoiceRow("Interface language", "", "ui_language", {});
  for (const i18n::Language& available : i18n::languages()) {
    language.options.push_back({available.id, available.name});
  }
  language.changed = [this] {
    i18n::ApplyLanguageOption();
    // This row is replaced too.
    Defer([this] {
      BuildPages();
      emulator_window_.UpdateTitle();
    });
  };

  Row fullscreen = SwitchRow(
      "Full screen", "Also used the next time XWK starts", "fullscreen");
  fullscreen.set = [this](const std::string& value) {
    Defer([this, on = value == kTrue] {
      emulator_window_.SetFullscreen(on);
      save_pending_ = true;
    });
  };
  fullscreen.get = [this] {
    return BoolText(emulator_window_.window()->IsFullscreen());
  };
  Row games_folder =
      PathRow("Games folder", "Its games are listed in the main window",
              "games_folder", true, "None");
  games_folder.changed = [this] { emulator_window_.game_library_.Refresh(); };
  page(Page::kGeneral).sections = {
      {"Window",
       {fullscreen,
        SwitchRow("Ignore double clicks",
                  "Keeps a double click from changing to full screen",
                  "disable_doubleclick_fullscreen"),
        TextRow("Window width", "In pixels", "window_size_x", "",
                Applies::kNextStart),
        TextRow("Window height", "In pixels", "window_size_y", "",
                Applies::kNextStart),
        ButtonRow("Original window size", "", "Reset",
                  [this] {
                    emulator_window_.window()->ResetLogicalSizeToDefault();
                  })}},
      {"Interface",
       {language,
        SliderRow("Text size", "", "font_size", 8, 32, "%d px", true,
                  Applies::kNextStart),
        PathRow("Custom font", "Leave empty to use the font of XWK",
                "custom_font_path", false, ".ttf file", Applies::kNextStart),
        SliderRow("Recent games", "How many are remembered",
                  "recent_titles_entry_amount", 0, 30, "%d", true),
        SwitchRow("Achievement notifications", "Shown over the game",
                  "show_achievement_notification"),
        PathRow("Notification sound", "", "notification_sound_path", false,
                ".wav file")}},
      {"Games",
       {games_folder,
        SwitchRow("Apply patches", "Community fixes for each game",
                  "apply_patches", Applies::kNextStart),
        SwitchRow("Allow plugins", "Loads the plugins in the plugins folder",
                  "allow_plugins", Applies::kNextStart),
        SwitchRow("Apply title updates", "The updates installed for the game",
                  "apply_title_update", Applies::kNextGame),
        ChoiceRow("Process priority", "May affect the performance",
                  "priority_class",
                  {{"0", "Normal"}, {"1", "Above normal"}, {"2", "High"}},
                  Applies::kNextStart)}},
      {"Discord",
       {SwitchRow("Show activity in Discord", "Needs the application ID",
                  "discord", Applies::kNextStart),
        TextRow("Application ID", "", "discord_app_id", "Empty: off",
                Applies::kNextStart)}},
  };
}

void SettingsView::BuildKinect() {
  Row sensor = ChoiceRow(
      "Sensor used by games",
      "Automatic uses the Kinect 360 if one is connected, or the emulated "
      "player",
      "kinect",
      {{"auto", "Automatic"},
       {"real", "Kinect 360"},
       {"idle", "Emulated player"},
       {"empty", "Nobody in view"},
       {"off", "No Kinect"}},
      Applies::kNextGame);
  sensor.changed = [this] {
    if (kinect_check_.is_on()) {
      kinect_check_.Start();
    }
  };
  page(Page::kKinect).sections = {
      {"Sensor",
       {sensor,
        SwitchRow("Mirror the camera",
                  "Games expect the image of the player as in a mirror",
                  "kinect_mirror"),
        SwitchRow("Check when XWK starts", "Opens this page with the sensor on",
                  "kinect_check", Applies::kNextStart)}},
      {"Tests",
       {ChoiceRow("Movement of the emulated player",
                  "Wave swings both arms once per second", "kinect_motion",
                  {{"", "Still"}, {"wave", "Wave"}}, Applies::kNextGame)}},
  };
}

void SettingsView::BuildGraphics() {
  const auto apply_display = [this] {
    emulator_window_.ApplyDisplayConfigForCvars();
  };
  Row antialiasing = ChoiceRow(
      "Anti-aliasing", "", "postprocess_antialiasing",
      {{"", "None"}, {"fxaa", "FXAA"}, {"fxaa_extreme", "FXAA extreme"}});
  antialiasing.changed = apply_display;
  Row scaling = ChoiceRow(
      "Scaling and sharpening", "FXAA is recommended with CAS and FSR",
      "postprocess_scaling_and_sharpening",
      {{"", "Bilinear"}, {"cas", "AMD CAS"}, {"fsr", "AMD FSR 1.0"}});
  scaling.changed = apply_display;
  Row fsr =
      SliderRow("FSR sharpness reduction", "Lower is sharper",
                "postprocess_ffx_fsr_sharpness_reduction", 0, 2, "%.2f", false);
  fsr.changed = apply_display;
  Row cas = SliderRow("CAS additional sharpness", "Higher is sharper",
                      "postprocess_ffx_cas_additional_sharpness", 0, 1, "%.2f",
                      false);
  cas.changed = apply_display;
  Row dither =
      SwitchRow("Dithering", "Smoother gradients", "postprocess_dither");
  dither.changed = apply_display;

  Row resolution =
      ChoiceRow("Internal resolution", "Multiplies the resolution of the game",
                "draw_resolution_scale_x",
                {{"1", "1x"},
                 {"2", "2x"},
                 {"3", "3x"},
                 {"4", "4x"},
                 {"5", "5x"},
                 {"6", "6x"},
                 {"7", "7x"}},
                Applies::kNextStart);
  resolution.twin_variable = "draw_resolution_scale_y";

  page(Page::kGraphics).sections = {
      {"Video",
       {ChoiceRow("Graphics API", "", "gpu",
                  {{"any", "Automatic"},
#if XE_PLATFORM_WIN32
                   {"d3d12", "Direct3D 12"},
#endif
                   {"vulkan", "Vulkan"},
                   {"null", "None (for tests)"}},
                  Applies::kNextStart),
        ChoiceRow("Graphics card (Direct3D 12)", "", "d3d12_adapter",
                  {{"-1", "Automatic"},
                   {"0", "Adapter 0"},
                   {"1", "Adapter 1"},
                   {"2", "Adapter 2"},
                   {"-2", "Software (WARP)"}},
                  Applies::kNextStart),
        ChoiceRow("Graphics card (Vulkan)", "", "vulkan_device",
                  {{"-1", "Automatic"},
                   {"0", "Device 0"},
                   {"1", "Device 1"},
                   {"2", "Device 2"}},
                  Applies::kNextStart),
        resolution,
        ChoiceRow("Anisotropic filtering", "", "anisotropic_override",
                  {{"-1", "Set by the game"},
                   {"0", "Off"},
                   {"1", "1x"},
                   {"2", "2x"},
                   {"3", "4x"},
                   {"4", "8x"},
                   {"5", "16x"}}),
        SwitchRow("Compile shaders in the background",
                  "Less stutter, but objects may be missing for a moment",
                  "async_shader_compilation"),
        SwitchRow("Keep shaders on disk", "No need to compile them again",
                  "store_shaders", Applies::kNextGame)}},
      {"Frames and aspect ratio",
       {SwitchRow("VSync", "", "vsync"),
        TextRow("Frame rate limit", "In FPS; 0: no limit, or 60 with VSync",
                "framerate_limit"),
        SwitchRow("Show the frame rate", "FPS, in the corner of the screen",
                  "fps_overlay"),
        SwitchRow("Variable refresh rate and tearing",
                  "In full screen, with Direct3D 12",
                  "d3d12_allow_variable_refresh_rate_and_tearing",
                  Applies::kNextStart),
        SwitchRow("Keep the aspect ratio", "With bars around the image",
                  "present_letterbox"),
        SliderRow("Horizontal safe area", "", "present_safe_area_x", 1, 100,
                  "%d%%", true),
        SliderRow("Vertical safe area", "", "present_safe_area_y", 1, 100,
                  "%d%%", true)}},
      {"Post-processing", {antialiasing, scaling, fsr, cas, dither}},
      {"Compatibility",
       {ChoiceRow("Render targets (Direct3D 12)",
                  "ROV is more accurate and slower", "render_target_path_d3d12",
                  {{"", "Automatic"}, {"rtv", "RTV"}, {"rov", "ROV"}},
                  Applies::kNextStart),
        ChoiceRow("Render targets (Vulkan)", "FSI is more accurate and slower",
                  "render_target_path_vulkan",
                  {{"", "Automatic"}, {"fbo", "FBO"}, {"fsi", "FSI"}},
                  Applies::kNextStart),
        ChoiceRow("Resolve readback", "Lets the CPU read rendered images",
                  "readback_resolve",
                  {{"none", "Off"}, {"fast", "Fast"}, {"full", "Full"}}),
        ChoiceRow("Occlusion queries", "", "occlusion_query",
                  {{"fast", "Fast"},
                   {"fast-alt", "Fast, alternative"},
                   {"fake", "Fake"},
                   {"strict", "Strict"}}),
        SwitchRow("Memexport readback", "Needed by some games",
                  "readback_memexport"),
        SwitchRow("Refresh the memory pages", "Fixes models that don't appear",
                  "clear_memory_page_state"),
        ButtonRow("GPU caches", "", "Clear",
                  [this] { emulator_window_.GpuClearCaches(); })}},
  };
}

void SettingsView::BuildAudio() {
  const auto player = [this] {
    return emulator_window_.emulator()->audio_media_player();
  };
  const auto has_player = [player] { return player() != nullptr; };

  Row pause = ButtonRow("Playback", "", "Pause or resume", [player] {
    if (player()->IsPaused()) {
      player()->Continue();
    } else {
      player()->Pause();
    }
  });
  pause.enabled = [player] { return player() && !player()->IsIdle(); };
  Row player_volume = SliderRow("Player volume", "", "", 0, 100, "%d%%", true);
  player_volume.get = [player] {
    return fmt::format(
        "{}", player() ? std::lround(*player()->GetVolume() * 100.0f) : 0);
  };
  player_volume.set = [player](const std::string& value) {
    player()->SetVolume(float(ParseNumber(value) / 100.0));
  };
  player_volume.enabled = has_player;

  auto& flags = console_settings_.user.audio_flags;
  auto& volume = console_settings_.user.music_volume;
  Row music_volume = SliderRow("Music volume", "", "", 0, 100, "%d%%", true,
                               Applies::kWhenStopped);
  music_volume.get = [&volume] {
    return fmt::format("{}", std::lround(volume.get() * 100.0f));
  };
  music_volume.set = [this, &volume](const std::string& value) {
    volume = float(ParseNumber(value) / 100.0);
    SaveConsoleSettings();
  };

  page(Page::kAudio).sections = {
      {"Output",
       {ChoiceRow("Audio system", "", "apu",
                  {{"any", "Automatic"},
#if XE_PLATFORM_WIN32
                   {"xaudio2", "XAudio2"},
#endif
                   {"sdl", "SDL"},
                   {"nop", "None"}},
                  Applies::kNextStart),
        SwitchRow("Mute", "", "mute"),
        ChoiceRow("XMA decoder", "New is the most stable", "xma_decoder",
                  {{"new", "New"},
                   {"old", "Old"},
                   {"master", "Master"},
                   {"fake", "No sound"}},
                  Applies::kNextStart),
        SwitchRow("Decode XMA in its own thread",
                  "May sound better when off, but slower",
                  "use_dedicated_xma_thread", Applies::kNextStart)}},
      {"Music player (XMP)",
       {SwitchRow("Use the music player", "Music of the console during games",
                  "enable_xmp"),
        pause, player_volume}},
      {"Audio of the console",
       {FlagRow("Mono", "", flags, kernel::X_AUDIO_FLAGS::AnalogMono),
        FlagRow("Dolby Pro Logic", "", flags,
                kernel::X_AUDIO_FLAGS::DolbyProLogic),
        FlagRow("Dolby Digital", "", flags,
                kernel::X_AUDIO_FLAGS::DolbyDigital),
        FlagRow("Dolby Digital with WMA Pro", "", flags,
                kernel::X_AUDIO_FLAGS::DolbyDigitalWithWMAPRO),
        FlagRow("Low latency", "Not supported yet", flags,
                kernel::X_AUDIO_FLAGS::LowLatency),
        music_volume}},
  };
}

void SettingsView::BuildControls() {
  Row vibration = SwitchRow("Vibration", "", "vibration");
  vibration.set = [this](const std::string&) {
    emulator_window_.ToggleControllerVibration();
    save_pending_ = true;
  };

  struct Binding {
    const char* label;
    const char* variable;
  };
  constexpr Binding kBindings[] = {
      {"A", "keybind_a"},
      {"B", "keybind_b"},
      {"X", "keybind_x"},
      {"Y", "keybind_y"},
      {"Left bumper", "keybind_left_shoulder"},
      {"Right bumper", "keybind_right_shoulder"},
      {"Left trigger", "keybind_left_trigger"},
      {"Right trigger", "keybind_right_trigger"},
      {"Start", "keybind_start"},
      {"Back", "keybind_back"},
      {"D-pad up", "keybind_dpad_up"},
      {"D-pad down", "keybind_dpad_down"},
      {"D-pad left", "keybind_dpad_left"},
      {"D-pad right", "keybind_dpad_right"},
      {"Left stick up", "keybind_left_thumb_up"},
      {"Left stick down", "keybind_left_thumb_down"},
      {"Left stick left", "keybind_left_thumb_left"},
      {"Left stick right", "keybind_left_thumb_right"},
      {"Right stick up", "keybind_right_thumb_up"},
      {"Right stick down", "keybind_right_thumb_down"},
      {"Right stick left", "keybind_right_thumb_left"},
      {"Right stick right", "keybind_right_thumb_right"},
      {"Left stick press", "keybind_left_thumb"},
      {"Right stick press", "keybind_right_thumb"},
      {"Guide", "keybind_guide"},
  };
  Section keys{"Keys of the emulated controller", {}};
  for (const Binding& binding : kBindings) {
    keys.rows.push_back(KeyRow(binding.label, "", binding.variable));
  }

  page(Page::kControls).sections = {
      {"Controller",
       {ChoiceRow("Input system", "", "hid",
                  {{"any", "Automatic"},
                   {"sdl", "SDL"},
#if XE_PLATFORM_WIN32
                   {"xinput", "XInput"},
#endif
                   {"keyboard", "Keyboard"},
                   {"nop", "None"}},
                  Applies::kNextStart),
        vibration,
        SliderRow("Left stick dead zone", "", "left_stick_deadzone_percentage",
                  0, 0.95, "%.2f", false),
        SliderRow("Right stick dead zone", "",
                  "right_stick_deadzone_percentage", 0, 0.95, "%.2f", false),
        SwitchRow("Send the Guide button to games", "", "guide_button",
                  Applies::kNextStart),
        TextRow("Kind of controller in each port",
                "Guitar, drums, dance pad and others, as port:kind",
                "controller_subtypes", "0:dance_pad", Applies::kNextStart),
        TextRow("Whammy bar on the stick", "Ports, separated by commas",
                "guitar_whammy_on_stick", "0,2", Applies::kNextStart),
        PathRow("SDL mappings", "", "mappings_file", false, "",
                Applies::kNextStart)}},
      {"Keyboard",
       {ChoiceRow("Keyboard mode", "", "keyboard_mode",
                  {{"0", "Off"},
                   {"1", "Emulates a controller"},
                   {"2", "Passthrough"}}),
        ChoiceRow("Emulated port", "", "keyboard_user_index",
                  {{"0", "Port 1"},
                   {"1", "Port 2"},
                   {"2", "Port 3"},
                   {"3", "Port 4"}})}},
      keys,
  };
}

void SettingsView::BuildShortcuts() {
  const char* const guide =
      IsUseNexusForGameBarEnabled() || !cvars::guide_button ? "Back +"
                                                            : "Guide +";
  page(Page::kShortcuts).sections = {
      {"Keyboard",
       {KeyRow("Open game", "Ctrl+O"), KeyRow("Settings", "Ctrl+,"),
        KeyRow("Last game", "F9"), KeyRow("Full screen", "F11"),
        KeyRow("Screenshot", "F12"), KeyRow("Graphics settings", "F6"),
        KeyRow("Normal speed", "Num *"), KeyRow("Half the speed", "Num -"),
        KeyRow("Double the speed", "Num +"),
        KeyRow("Clear the GPU caches", "F5"), KeyRow("Trace a frame", "F4"),
        KeyRow("Documentation", "F1"), KeyRow("Commit of this build", "F2"),
        KeyRow("Debug the game", "Pause")}},
      {"Controller",
       {SwitchRow("Controller shortcuts", "The ones below, also during a game",
                  "controller_hotkeys", Applies::kNextStart)}},
      {guide,
       {KeyRow("Full screen", "Y"), KeyRow("Resolve readback", "A"),
        KeyRow("Log on or off", "B"), KeyRow("Refresh the memory pages", "X"),
        KeyRow("Clear the GPU caches", "RB"), KeyRow("Vibration", "LB"),
        KeyRow("Double the speed", "Up"), KeyRow("Half the speed", "Down"),
        KeyRow("Normal speed", "Right")}},
  };
}

void SettingsView::BuildConsole() {
  auto& user = console_settings_.user;
  auto& secured = console_settings_.secured;

  const std::vector<Option> languages = {
      {"1", "English"},    {"2", "Japanese"},
      {"3", "German"},     {"4", "French"},
      {"5", "Spanish"},    {"6", "Italian"},
      {"7", "Korean"},     {"8", "Traditional Chinese"},
      {"9", "Portuguese"}, {"11", "Polish"},
      {"12", "Russian"},   {"13", "Swedish"},
      {"14", "Turkish"},   {"15", "Norwegian"},
      {"16", "Dutch"},     {"17", "Simplified Chinese"}};

  // XOnlineCountry, in the order of the codes; 17 and 94 aren't used.
  constexpr const char* kCountries[] = {
      "",   "AE", "AL", "AM", "AR", "AT", "AU", "AZ", "BE", "BG", "BH",
      "BN", "BO", "BR", "BY", "BZ", "CA", "",   "CH", "CL", "CN", "CO",
      "CR", "CZ", "DE", "DK", "DO", "DZ", "EC", "EE", "EG", "ES", "FI",
      "FO", "FR", "GB", "GE", "GR", "GT", "HK", "HN", "HR", "HU", "ID",
      "IE", "IL", "IN", "IQ", "IR", "IS", "IT", "JM", "JO", "JP", "KE",
      "KG", "KR", "KW", "KZ", "LB", "LI", "LT", "LU", "LV", "LY", "MA",
      "MC", "MK", "MN", "MO", "MV", "MX", "MY", "NI", "NL", "NO", "NZ",
      "OM", "PA", "PE", "PH", "PK", "PL", "PR", "PT", "PY", "QA", "RO",
      "RU", "SA", "SE", "SG", "SI", "SK", "",   "SV", "SY", "TH", "TN",
      "TR", "TT", "TW", "UA", "US", "UY", "UZ", "VE", "VN", "YE", "ZA"};
  std::vector<Option> countries;
  for (size_t i = 0; i < std::size(kCountries); ++i) {
    if (*kCountries[i]) {
      countries.push_back({std::to_string(i), kCountries[i]});
    }
  }

  Row time_zone = ChoiceRow("Time zone", "", "", {}, Applies::kWhenStopped);
  for (size_t i = 0; i < kernel::kTimezones.size(); ++i) {
    time_zone.options.push_back(
        {std::to_string(i), kernel::kTimezones[i].name});
  }
  time_zone.get = [&user]() -> std::string {
    const kernel::TimeZone current = {user.time_zone_bias, user.tz_std_name,
                                      user.tz_dlt_name,    user.tz_std_date,
                                      user.tz_dlt_date,    user.tz_std_bias,
                                      user.tz_dlt_bias};
    const auto it = std::ranges::find(kernel::kTimezones, current);
    // GMT if it's unknown.
    const size_t index = it != kernel::kTimezones.cend()
                             ? size_t(it - kernel::kTimezones.cbegin())
                             : 0x19;
    return std::to_string(index);
  };
  time_zone.set = [this, &user](const std::string& value) {
    const kernel::TimeZone& zone =
        kernel::kTimezones[xe::string_util::from_string<uint32_t>(value)];
    user.time_zone_bias = zone.timezone_bias;
    user.tz_std_name = zone.tz_std_name;
    user.tz_dlt_name = zone.tz_dlt_name;
    user.tz_std_date = zone.tz_std_date;
    user.tz_dlt_date = zone.tz_dlt_date;
    user.tz_std_bias = zone.tz_std_bias;
    user.tz_dlt_bias = zone.tz_dlt_bias;
    SaveConsoleSettings();
  };

  Row resolution = ChoiceRow("Resolution", "The one reported to the game", "",
                             {}, Applies::kWhenStopped);
  for (const kernel::Resolution& mode : kernel::XVGAResolution) {
    resolution.options.push_back({std::to_string(mode.to_host()), mode.name_});
  }
  resolution.get = [&user] {
    return std::to_string(uint32_t(user.av_pack_hdmi_sz.get()));
  };
  resolution.set = [this, &user](const std::string& value) {
    const uint32_t size = xe::string_util::from_string<uint32_t>(value);
    user.av_pack_hdmi_sz = int32_t(size);
    const uint32_t widescreen = uint32_t(kernel::X_VIDEO_FLAGS::Widescreen);
    user.video_flags = kernel::Resolution(size).is_widescreen()
                           ? user.video_flags | widescreen
                           : user.video_flags & ~widescreen;
    SaveConsoleSettings();
  };
  Row widescreen = FlagRow("Widescreen", "", user.video_flags,
                           kernel::X_VIDEO_FLAGS::Widescreen);
  widescreen.enabled = [&user] {
    return !kernel::Resolution(user.av_pack_hdmi_sz.get()).is_widescreen();
  };

  // The options are the profiles, listed when drawn.
  Row profile = FieldRow("Default profile", user.default_profile, {});

  page(Page::kConsole).sections = {
      {"Language and region",
       {FieldRow("Language", user.language, languages),
        FieldRow("Country", user.country, countries), time_zone,
        FlagRow("24-hour clock", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::TwentyFourHourClock),
        FlagRow("Turn off daylight saving time", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::DSTOff)}},
      {"Video of the console",
       {FieldRow("Video region", secured.av_region,
                 {{std::to_string(0x00400100), "NTSC"},
                  {std::to_string(0x00400200), "NTSC-J"},
                  {std::to_string(0x00400400), "PAL"},
                  {std::to_string(0x00800300), "PAL 50 Hz"}}),
        resolution, widescreen,
        ChoiceRow("Video cable", "", "avpack",
                  {{"8", "HDMI"},
                   {"4", "HDMI and audio"},
                   {"6", "VGA"},
                   {"3", "Component, 480p"},
                   {"0", "Component, PAL-60"},
                   {"2", "SCART, PAL-60"},
                   {"5", "Composite, PAL-60"},
                   {"7", "TV, PAL-60"}},
                  Applies::kNextGame),
        SwitchRow("3D mode", "", "enable_3d_mode", Applies::kNextGame),
        SwitchRow("Interlaced", "", "interlaced", Applies::kNextGame)}},
      {"System",
       {profile,
        FlagRow("Parental control", "", user.parental_control_flags,
                kernel::X_PC_FLAGS::PCEnabled),
        FlagRow("Dashboard already set up", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::DashboardInitialized),
        FlagRow("IPTV already set up", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::IPTVEnabled),
        FlagRow("DVR already set up", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::IPTVDVREnabled),
        FlagRow("Kinect already set up", "", user.retail_flags,
                kernel::X_RETAIL_FLAGS::KinectInitialized),
        SwitchRow("Avatars", "Some games may crash",
                  "allow_avatar_initialization", Applies::kNextGame),
        SwitchRow("Microphone", "Only for tests", "allow_mic_initialization",
                  Applies::kNextGame)}},
      {"Network",
       {BytesRow("MAC address", secured.mac_address),
        BytesRow("Network ID", secured.online_network_id)}},
  };
}

void SettingsView::BuildContent() {
  // These show other windows or change the ones drawn now.
  const auto deferred = [this](void (EmulatorWindow::*function)()) {
    return [this, function] {
      Defer([this, function] { (emulator_window_.*function)(); });
    };
  };
  page(Page::kContent).sections = {
      {"Profiles",
       {ButtonRow(
           "Profiles", "Create, edit and delete them, and sign in to each port",
           "Manage", deferred(&EmulatorWindow::ToggleProfilesConfigDialog))}},
      {"Installed content",
       {ButtonRow("Install", "Downloadable content and title updates",
                  "Choose files", deferred(&EmulatorWindow::InstallContent)),
        ButtonRow(
            "Extract", "Takes the files out of a package", "Choose files",
            [this] { Defer([this] { emulator_window_.ExtractContent(); }); }),
        ButtonRow("Installed", "Start, extract or delete", "Show list",
                  deferred(&EmulatorWindow::ToggleContentListDialog)),
        ButtonRow("Content folder", "", "Open folder",
                  deferred(&EmulatorWindow::ShowContentDirectory)),
        ChoiceRow("Content licenses", "", "license_mask",
                  {{"0", "None"}, {"1", "First"}, {"-1", "All"}},
                  Applies::kNextGame)}},
      {"ZAR packages",
       {ButtonRow("Create a package", "Compresses the folder of a game",
                  "Create", deferred(&EmulatorWindow::CreateZarchive)),
        ButtonRow("Extract a package", "", "Extract",
                  deferred(&EmulatorWindow::ExtractZarchive))}},
      {"Folders",
       {PathRow("Data of XWK", "Profiles, screenshots and others",
                "storage_root", true, "Default", Applies::kNextStart),
        PathRow("Saves and content", "", "content_root", true, "Default",
                Applies::kNextStart),
        PathRow("Cache", "Can be deleted without losing saves", "cache_root",
                true, "Default", Applies::kNextStart),
        SwitchRow("Mount the cache", "", "mount_cache", Applies::kNextStart),
        SwitchRow("Mount a memory unit", "", "mount_memory_unit",
                  Applies::kNextStart),
        SwitchRow("Mount scratch", "", "mount_scratch", Applies::kNextStart),
        SwitchRow("Ask where to save", "When the game asks for a device",
                  "storage_selection_dialog")}},
  };
}

void SettingsView::BuildDiagnostics() {
  Row speed = ChoiceRow("Emulation speed", "Until XWK closes", "",
                        {{"0.25", "0.25x"},
                         {"0.5", "0.5x"},
                         {"1", "1x"},
                         {"2", "2x"},
                         {"4", "4x"}});
  speed.get = [] { return fmt::format("{:g}", Clock::guest_time_scalar()); };
  speed.set = [this](const std::string& value) {
    Clock::set_guest_time_scalar(ParseNumber(value));
    emulator_window_.UpdateTitle();
  };

  Row trace =
      ButtonRow("Trace a frame", "Contains data of the game: don't share it",
                "Trace", [this] { emulator_window_.GpuTraceFrame(); });
  trace.enabled = [this] { return IsTitleOpen(); };
  Row guest_debugger = ButtonRow(
      "Debug the game", "Needs --debug; pauses the emulation", "Break",
      [this] { Defer([this] { emulator_window_.CpuBreakIntoDebugger(); }); });
  guest_debugger.enabled = [this] { return IsTitleOpen(); };
  Row host_debugger =
      ButtonRow("Debug XWK", "Needs a debugger attached to XWK", "Break",
                [this] { emulator_window_.CpuBreakIntoHostDebugger(); });
  host_debugger.enabled = [] { return xe::debugging::IsDebuggerAttached(); };

  page(Page::kDiagnostics).sections = {
      {"Speed", {speed}},
      {"Log",
       {ChoiceRow("Log level", "", "log_level",
                  {{"0", "Errors"},
                   {"1", "Warnings"},
                   {"2", "Information"},
                   {"3", "Debug"}}),
        SwitchRow("Log frequent calls", "A much larger log",
                  "log_high_frequency_kernel_calls")}},
      {"Tools",
       {trace,
        TextRow("Trace path", "Start of the names of the files",
                "trace_gpu_prefix"),
        guest_debugger, host_debugger}},
  };
}

void SettingsView::BuildHelp() {
  const auto open = [](const char* url) {
    return [url] { LaunchWebBrowser(url); };
  };
  page(Page::kHelp).sections = {
      {"Help",
       {ButtonRow("Documentation", "", "Open", open(XWK_README_URL)),
        ButtonRow("Compatible games", "", "Open", open(XWK_COMPATIBILITY_URL)),
        ButtonRow("Report a problem", "", "Open", open(XWK_ISSUES_URL))}},
      {"Version",
       {ButtonRow(
            "Commit of this build",
            XE_BUILD_BRANCH "@" XE_BUILD_COMMIT_SHORT " on " XE_BUILD_DATE,
            "See on GitHub", [this] { emulator_window_.ShowBuildCommit(); }),
        ButtonRow("Recent changes", "", "See on GitHub",
                  open(XWK_REPOSITORY_URL "/compare/" XE_BUILD_COMMIT
                                          "..." XE_BUILD_BRANCH)),
        ButtonRow("About XWK",
                  "Based on Xenia Canary, under the BSD 3-Clause license",
                  "Open", open(XWK_REPOSITORY_URL))}},
  };
}

// i18n-end

void SettingsView::BuildAllOptions() {
  std::set<std::string> known(std::begin(kHiddenVariables),
                              std::end(kHiddenVariables));
  for (const PageContent& content : pages_) {
    for (const Section& section : content.sections) {
      for (const Row& row : section.rows) {
        known.insert(row.variable);
        known.insert(row.twin_variable);
      }
    }
  }
  std::map<std::string, Section> categories;
  for (const auto& [name, variable] : *cvar::ConfigVars) {
    if (variable->is_transient() || known.contains(name)) {
      continue;
    }
    const std::string& category = variable->category();
    Section& section = categories[category];
    section.title = category;
    // Many are read all the time by the emulation, so never change them under
    // a running game.
    section.rows.push_back(MakeRow(
        cvar_access::IsBool(variable) ? RowKind::kSwitch : RowKind::kText, name,
        variable->description(), name, Applies::kNextStart));
  }
  for (auto& [category, section] : categories) {
    page(Page::kAllOptions).sections.push_back(std::move(section));
  }
}

// Drawing

void SettingsView::Draw() {
  const ImVec2 area = ImGui::GetWindowSize();
  const ImVec2 size(
      std::max(S(320.0f), std::min(S(kDesignWidth), area.x - S(32.0f))),
      std::max(S(240.0f), std::min(S(kDesignHeight), area.y - S(32.0f))));
  ImGui::SetCursorPos(
      ImVec2(std::max(0.0f, std::floor((area.x - size.x) * 0.5f)),
             std::max(0.0f, std::floor((area.y - size.y) * 0.5f))));

  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(10.0f), S(7.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(12.0f));
  ImGui::PushStyleColor(ImGuiCol_ChildBg, shell::kColorPanel);
  ImGui::BeginChild(
      "##panel", size, ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened,
      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PopStyleColor();
  ImGui::PopStyleVar();

  // Narrower categories in a small window.
  const float sidebar_width = std::min(S(kSidebarWidth), size.x * 0.32f);
  DrawSidebar(ImVec2(sidebar_width, size.y));

  ImGui::SetCursorPos(ImVec2(sidebar_width, 0.0f));
  ImGui::BeginChild(
      "##content", ImVec2(size.x - sidebar_width, size.y),
      ImGuiChildFlags_NavFlattened,
      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  DrawHeader();
  const std::string filter = FoldText(search_);
  const float notice_height = start_values_.empty() ? 0.0f : S(60.0f);
  const float header_height = ImGui::GetCursorPosY();
  ImGui::BeginChild(
      "##page",
      ImVec2(size.x - sidebar_width,
             std::max(1.0f, size.y - header_height - notice_height)),
      ImGuiChildFlags_NavFlattened);
  if (scroll_to_top_) {
    scroll_to_top_ = false;
    ImGui::SetScrollY(0.0f);
  }
  DrawPage(current_page_, filter);
  ImGui::EndChild();
  if (notice_height > 0.0f) {
    DrawRestartNotice();
  }
  DrawResetPopup();
  ImGui::EndChild();

  // A window over the settings, or a list open in the last frame, takes the
  // key instead.
  const bool is_popup_open = ImGui::IsPopupOpen(
      "", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
  if (!is_popup_open && !was_popup_open_ && !ImGui::GetIO().WantTextInput &&
      ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
      (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
       ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false))) {
    Close();
  }
  was_popup_open_ = is_popup_open;

  ImGui::EndChild();
  ImGui::PopStyleVar();

  // Not while a slider is moving.
  if (save_pending_ && !ImGui::IsAnyItemActive()) {
    save_pending_ = false;
    config::SaveConfig();
  }
}

void SettingsView::DrawSidebar(ImVec2 size) {
  ImGui::PushStyleColor(ImGuiCol_ChildBg, shell::kColorSidebar);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(12.0f));
  ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
  ImGui::BeginChild("##sidebar", size, ImGuiChildFlags_NavFlattened);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor();

  const float margin = S(12.0f);
  const float width = size.x - margin * 2.0f;
  ImGui::SetCursorPos(ImVec2(S(20.0f), S(18.0f)));
  shell::PushTitleFont(21.0f);
  ImGui::TextUnformatted(Tr("Settings"));
  shell::PopFont();

  ImGui::SetCursorPos(ImVec2(margin, ImGui::GetCursorPosY() + S(12.0f)));
  const ImVec2 search_min = ImGui::GetCursorScreenPos();
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(34.0f), S(7.0f)));
  ImGui::SetNextItemWidth(width);
  if (shell::InputText("##search", Tr("Search"), &search_)) {
    scroll_to_top_ = true;
  }
  ImGui::PopStyleVar();
  const float search_icon = S(16.0f);
  shell::DrawIcon(
      ImGui::GetWindowDrawList(), shell::kIconSearch,
      ImVec2(search_min.x + S(10.0f),
             search_min.y + (ImGui::GetItemRectSize().y - search_icon) * 0.5f),
      search_icon, shell::kColorTextSoft);
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12.0f));

  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const float row_height = S(38.0f);
  const float icon_size = S(18.0f);
  for (size_t i = 0; i < pages_.size(); ++i) {
    const bool selected = search_.empty() && size_t(current_page_) == i;
    ImGui::PushID(int(i));
    ImGui::SetCursorPosX(margin);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##page", ImVec2(width, row_height),
                               ImGuiButtonFlags_EnableNav)) {
      search_.clear();
      SelectPage(Page(i));
    }
    const bool hovered = ImGui::IsItemHovered();
    if (selected || hovered) {
      draw_list->AddRectFilled(
          min, ImVec2(min.x + width, min.y + row_height),
          selected ? shell::kColorAccentSoft : shell::kColorControl, S(8.0f));
    }
    const ImU32 color =
        selected ? IM_COL32_WHITE : IM_COL32(196, 200, 209, 255);
    shell::DrawIcon(
        draw_list, pages_[i].icon,
        ImVec2(min.x + S(10.0f), min.y + (row_height - icon_size) * 0.5f),
        icon_size, color);
    if (selected) {
      shell::PushTitleFont(14.0f);
    }
    const float text_x = S(39.0f);
    shell::DrawTextAt(
        draw_list,
        ImVec2(min.x + text_x,
               min.y + (row_height - ImGui::GetTextLineHeight()) * 0.5f),
        color, pages_[i].name, width - text_x - S(6.0f));
    if (selected) {
      shell::PopFont();
    }
    ImGui::PopID();
    ImGui::Dummy(ImVec2(1.0f, S(2.0f)));
  }
  ImGui::EndChild();
}

void SettingsView::DrawHeader() {
  const float button_height = S(36.0f);
  const float y = S(16.0f);
  const float right = ImGui::GetWindowWidth() - S(16.0f);
  shell::ButtonStyle style;
  style.text = shell::kColorTextSoft;

  const ImVec2 close_size(button_height, button_height);
  ImGui::SetCursorPos(ImVec2(right - close_size.x, y));
  if (shell::FlatButton("##close", shell::kIconClose, nullptr, style,
                        close_size)) {
    Close();
  }
  shell::ItemTooltip(Tr("Close (Esc)"));

  float title_end = right - close_size.x;
  const bool has_defaults = search_.empty() && current_page_ != Page::kHelp &&
                            current_page_ != Page::kDiagnostics;
  if (has_defaults) {
    const char* const text = Tr("Restore defaults");
    const ImVec2 reset_size(shell::FlatButtonSize(nullptr, text).x,
                            button_height);
    title_end -= reset_size.x + S(6.0f);
    ImGui::SetCursorPos(ImVec2(title_end, y));
    if (shell::FlatButton("##reset", nullptr, text, style, reset_size)) {
      ImGui::OpenPopup(kResetPopup);
    }
  }

  shell::PushTitleFont(21.0f);
  const ImVec2 window = ImGui::GetWindowPos();
  shell::DrawTextAt(
      ImGui::GetWindowDrawList(),
      ImVec2(
          window.x + S(kPageMargin),
          window.y + y + (button_height - ImGui::GetTextLineHeight()) * 0.5f),
      shell::kColorText,
      search_.empty() ? page(current_page_).name : Tr("Search results"),
      title_end - S(kPageMargin) - S(8.0f));
  shell::PopFont();
  ImGui::SetCursorPos(ImVec2(0.0f, y + button_height + S(12.0f)));
}

void SettingsView::DrawPage(Page drawn_page, const std::string& filter) {
  const float margin = S(kPageMargin);
  const float width = ImGui::GetWindowWidth() - margin * 2.0f;

  if (!filter.empty()) {
    int shown = 0;
    for (size_t i = 0; i < pages_.size(); ++i) {
      ImGui::PushID(int(i));
      shown += DrawSections(pages_[i], filter);
      ImGui::PopID();
    }
    if (!shown) {
      ImGui::SetCursorPosX(margin);
      ImGui::TextDisabled("%s", Tr("No settings found. Try another word."));
    }
    return;
  }

  if (drawn_page == Page::kKinect) {
    ImGui::SetCursorPosX(margin);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, shell::kColorCard);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(kCardRounding));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(S(kCardPadding), S(kCardPadding)));
    ImGui::BeginChild("##kinect_check", ImVec2(width, 0.0f),
                      ImGuiChildFlags_AutoResizeY |
                          ImGuiChildFlags_AlwaysUseWindowPadding |
                          ImGuiChildFlags_NavFlattened);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, S(6.0f)));
    if (IsTitleOpen()) {
      ImGui::TextDisabled("%s",
                          Tr("The game is using the sensor. Stop the game "
                             "to check the Kinect."));
    } else {
      kinect_check_.Draw(width - S(kCardPadding) * 2.0f);
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::Dummy(ImVec2(1.0f, S(20.0f)));
  } else if (drawn_page == Page::kAllOptions) {
    ImGui::SetCursorPosX(margin);
    ImGui::PushTextWrapPos(margin + width);
    ImGui::TextDisabled(
        "%s",
        Tr("The other options of the config file, with their names in it. "
           "Changing them may keep a game from working. They are used the next "
           "time XWK starts."));
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(1.0f, S(16.0f)));
  }
  DrawSections(page(drawn_page), "");
}

int SettingsView::DrawSections(const PageContent& content,
                               const std::string& filter) {
  const float margin = S(kPageMargin);
  const float width = ImGui::GetWindowWidth() - margin * 2.0f;
  int shown = 0;
  for (size_t i = 0; i < content.sections.size(); ++i) {
    const Section& section = content.sections[i];
    const std::string context =
        std::string(content.name) + " > " + section.title;
    std::vector<const Row*> rows;
    for (const Row& row : section.rows) {
      if (filter.empty() || ContainsText(row.label, filter) ||
          ContainsText(row.description, filter) ||
          ContainsText(row.variable, filter) || ContainsText(context, filter)) {
        rows.push_back(&row);
      }
    }
    if (rows.empty()) {
      continue;
    }
    ++shown;

    ImGui::PushID(int(i));
    ImGui::SetCursorPosX(margin);
    shell::PushTitleFont(14.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0xC9, 0xCD, 0xD6, 0xFF));
    ImGui::TextUnformatted(filter.empty() ? section.title.c_str()
                                          : context.c_str());
    ImGui::PopStyleColor();
    shell::PopFont();
    ImGui::Dummy(ImVec2(1.0f, S(8.0f)));

    if (rows.front()->kind == RowKind::kKey) {
      ImGui::SetCursorPosX(margin);
      DrawKeyRows(rows, width);
    } else {
      for (size_t j = 0; j < rows.size(); ++j) {
        ImDrawFlags corners = ImDrawFlags_RoundNone;
        if (rows.size() == 1) {
          corners = ImDrawFlags_RoundAll;
        } else if (j == 0) {
          corners = ImDrawFlags_RoundTop;
        } else if (j + 1 == rows.size()) {
          corners = ImDrawFlags_RoundBottom;
        }
        ImGui::SetCursorPosX(margin);
        DrawRow(*rows[j], width, corners, j != 0);
      }
    }
    ImGui::Dummy(ImVec2(1.0f, S(22.0f)));
    ImGui::PopID();
  }
  return shown;
}

float SettingsView::ControlWidth(const Row& row) {
  switch (row.kind) {
    case RowKind::kSwitch:
      return shell::SwitchSize().x;
    case RowKind::kSlider:
      return S(kSliderWidth);
    case RowKind::kButton:
      return shell::FlatButtonSize(nullptr, row.text.c_str()).x;
    case RowKind::kKey:
      return S(kKeyWidth);
    default:
      return S(kFieldWidth);
  }
}

void SettingsView::DrawRow(const Row& row, float width, ImDrawFlags corners,
                           bool divider) {
  const float padding = S(kCardPadding);
  const float control_width =
      std::min(ControlWidth(row), (width - padding * 2.0f) * 0.5f);
  const float text_width = width - padding * 3.0f - control_width;
  const bool is_raw = row.label == row.variable;
  // Descriptions of the raw options are long: the rest is in the tooltip.
  const std::string description =
      is_raw ? FirstLine(row.description) : row.description;

  const char* notice = nullptr;
  if (row.applies == Applies::kNextStart && !is_raw) {
    notice = Tr("After restart");
  } else if (row.applies == Applies::kNextGame) {
    notice = Tr("Next game");
  } else if (row.applies == Applies::kWhenStopped && IsTitleOpen()) {
    notice = Tr("Stop the game to change");
  }

  const float line_height = ImGui::GetTextLineHeight();
  float text_height = line_height;
  if (!description.empty()) {
    shell::PushSmallFont();
    text_height +=
        S(1.0f) + (is_raw ? ImGui::GetTextLineHeight()
                          : ImGui::CalcTextSize(description.c_str(), nullptr,
                                                false, text_width)
                                .y);
    shell::PopFont();
  }
  const float height = std::max(S(52.0f), text_height + S(16.0f));

  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max(min.x + width, min.y + height);
  const ImVec2 cursor = ImGui::GetCursorPos();
  if (!ImGui::IsRectVisible(min, max)) {
    ImGui::Dummy(ImVec2(width, height));
    return;
  }

  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(min, max, shell::kColorCard, S(kCardRounding),
                           corners);
  if (divider) {
    draw_list->AddLine(min, ImVec2(max.x, min.y), shell::kColorDivider);
  }

  const bool enabled = (!row.enabled || row.enabled()) &&
                       !(row.applies == Applies::kWhenStopped && IsTitleOpen());
  ImGui::BeginDisabled(!enabled);

  ImVec2 text(min.x + padding, min.y + (height - text_height) * 0.5f);
  shell::DrawTextAt(draw_list, text, ImGui::GetColorU32(shell::kColorText),
                    row.label, text_width);
  if (notice) {
    const float notice_x = ImGui::CalcTextSize(row.label.c_str()).x + S(10.0f);
    shell::PushSmallFont();
    shell::DrawTextAt(
        draw_list,
        ImVec2(text.x + notice_x,
               text.y + line_height - ImGui::GetTextLineHeight() - S(0.5f)),
        shell::kColorNotice, notice, text_width - notice_x);
    shell::PopFont();
  }
  if (!description.empty()) {
    text.y += line_height + S(1.0f);
    const ImU32 color = ImGui::GetColorU32(shell::kColorTextSoft);
    shell::PushSmallFont();
    if (is_raw) {
      shell::DrawTextAt(draw_list, text, color, description, text_width);
    } else {
      draw_list->AddText(ImGui::GetFont(), ImGui::GetFontSize(), text, color,
                         description.c_str(), nullptr, text_width);
    }
    shell::PopFont();
  }
  if (is_raw && !row.description.empty() &&
      ImGui::IsWindowHovered(ImGuiHoveredFlags_None) &&
      ImGui::IsMouseHoveringRect(min,
                                 ImVec2(min.x + padding + text_width, max.y))) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(S(12.0f), S(10.0f)));
    if (ImGui::BeginTooltip()) {
      ImGui::PushTextWrapPos(S(460.0f));
      ImGui::TextUnformatted(row.description.c_str());
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
    }
    ImGui::PopStyleVar();
  }

  float control_height = ImGui::GetFrameHeight();
  if (row.kind == RowKind::kSwitch) {
    control_height = shell::SwitchSize().y;
  } else if (row.kind == RowKind::kButton) {
    control_height = shell::FlatButtonSize(nullptr, "").y;
  }
  ImGui::SetCursorPos(
      ImVec2(cursor.x + width - padding - control_width,
             cursor.y + std::floor((height - control_height) * 0.5f)));
  ImGui::PushID(&row);
  DrawControl(row, control_width);
  ImGui::PopID();
  ImGui::EndDisabled();

  ImGui::SetCursorPos(cursor);
  ImGui::Dummy(ImVec2(width, height));
}

void SettingsView::DrawKeyRows(const std::vector<const Row*>& rows,
                               float width) {
  const float padding = S(kCardPadding);
  const float gap = S(28.0f);
  const float row_height = S(44.0f);
  const float column_width = (width - padding * 2.0f - gap) * 0.5f;
  const size_t lines = (rows.size() + 1) / 2;
  const float height = row_height * float(lines) + S(8.0f);

  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 cursor = ImGui::GetCursorPos();
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(min, ImVec2(min.x + width, min.y + height),
                           shell::kColorCard, S(kCardRounding));

  for (size_t i = 0; i < rows.size(); ++i) {
    const Row& row = *rows[i];
    const float x = padding + (i % 2 ? column_width + gap : 0.0f);
    const float y = S(4.0f) + row_height * float(i / 2);
    const bool is_editable = !row.variable.empty();
    const float key_width =
        is_editable ? S(kKeyWidth)
                    : ImGui::CalcTextSize(row.text.c_str()).x + S(18.0f);
    shell::DrawTextAt(
        draw_list,
        ImVec2(min.x + x,
               min.y + y + (row_height - ImGui::GetTextLineHeight()) * 0.5f),
        shell::kColorText, row.label, column_width - key_width - S(10.0f));
    if (is_editable) {
      ImGui::SetCursorPos(
          ImVec2(cursor.x + x + column_width - key_width,
                 cursor.y + y + (row_height - ImGui::GetFrameHeight()) * 0.5f));
      ImGui::PushID(&row);
      DrawTextControl(row, key_width);
      ImGui::PopID();
      shell::ItemTooltip(
          Tr("Keys separated by spaces: a letter, a number or a virtual key "
             "code like 0x26.\nBefore a letter, _ is without and ^ is with "
             "Shift."));
    } else {
      const float key_height = S(26.0f);
      const ImVec2 key_min(min.x + x + column_width - key_width,
                           min.y + y + (row_height - key_height) * 0.5f);
      draw_list->AddRectFilled(
          key_min, ImVec2(key_min.x + key_width, key_min.y + key_height),
          shell::kColorControl, S(5.0f));
      draw_list->AddText(
          ImVec2(key_min.x + S(9.0f),
                 key_min.y + (key_height - ImGui::GetTextLineHeight()) * 0.5f),
          shell::kColorText, row.text.c_str());
    }
  }
  ImGui::SetCursorPos(cursor);
  ImGui::Dummy(ImVec2(width, height));
}

void SettingsView::DrawControl(const Row& row, float width) {
  switch (row.kind) {
    case RowKind::kSwitch: {
      const bool on = GetValue(row) == kTrue;
      if (shell::Switch("##switch", on)) {
        SetValue(row, BoolText(!on));
      }
    } break;

    case RowKind::kChoice: {
      std::vector<Option> profiles;
      const std::vector<Option>* options = &row.options;
      if (options->empty()) {
        // The profiles.
        profiles.push_back({"0", Tr("None")});
        if (auto* kernel_state = emulator_window_.emulator()->kernel_state()) {
          for (const auto& [xuid, account] :
               *kernel_state->xam_state()->profile_manager()->GetAccounts()) {
            profiles.push_back(
                {std::to_string(xuid), account.GetGamertagString()});
          }
        }
        options = &profiles;
      }
      const std::string value = GetValue(row);
      const auto selected = std::ranges::find(*options, value, &Option::value);
      // Values from the config file that aren't in the list are shown too.
      const std::string& preview =
          selected != options->end() ? selected->label : value;
      ImGui::SetNextItemWidth(width);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                          ImVec2(S(4.0f), S(4.0f)));
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8.0f), S(6.0f)));
      if (ImGui::BeginCombo("##choice", preview.c_str())) {
        for (const Option& option : *options) {
          const bool is_selected = option.value == value;
          ImGui::PushID(option.value.c_str());
          if (ImGui::Selectable(option.label.c_str(), is_selected) &&
              !is_selected) {
            SetValue(row, option.value);
          }
          ImGui::PopID();
          if (is_selected) {
            ImGui::SetItemDefaultFocus();
          }
        }
        ImGui::EndCombo();
      }
      ImGui::PopStyleVar(2);
    } break;

    case RowKind::kSlider: {
      const double value = ParseNumber(GetValue(row));
      ImGui::SetNextItemWidth(width);
      if (row.whole) {
        int number = int(std::lround(value));
        if (ImGui::SliderInt("##slider", &number, int(row.minimum),
                             int(row.maximum), row.format.c_str(),
                             ImGuiSliderFlags_AlwaysClamp)) {
          SetValue(row, std::to_string(number));
        }
      } else {
        float number = float(value);
        if (ImGui::SliderFloat("##slider", &number, float(row.minimum),
                               float(row.maximum), row.format.c_str(),
                               ImGuiSliderFlags_AlwaysClamp)) {
          SetValue(row, fmt::format("{:.3f}", number));
        }
      }
    } break;

    case RowKind::kText:
      DrawTextControl(row, width);
      break;

    case RowKind::kPath: {
      const float button_width = ImGui::GetFrameHeight();
      DrawTextControl(row, width - button_width - S(4.0f));
      ImGui::SameLine(0.0f, S(4.0f));
      shell::ButtonStyle style;
      style.background = shell::kColorControl;
      if (shell::FlatButton("##browse", shell::kIconFolder, nullptr, style,
                            ImVec2(button_width, button_width))) {
        Defer([this, &row] { BrowsePath(row); });
      }
      shell::ItemTooltip(Tr("Browse"));
    } break;

    case RowKind::kButton: {
      shell::ButtonStyle style;
      style.background = shell::kColorControl;
      if (shell::FlatButton("##button", nullptr, row.text.c_str(), style)) {
        row.action();
      }
    } break;

    case RowKind::kKey:
      break;
  }
}

void SettingsView::DrawTextControl(const Row& row, float width) {
  const ImGuiID id = ImGui::GetID("##text");
  std::string shown = edited_id_ == id ? edited_text_ : GetValue(row);

  cvar::IConfigVar* variable =
      row.set ? nullptr : cvar_access::Find(row.variable);
  const bool is_valid = !variable || cvar_access::IsValid(variable, shown);
  if (!is_valid) {
    ImGui::PushStyleColor(ImGuiCol_Text, shell::kColorNotice);
  }
  ImGui::SetNextItemWidth(width);
  shell::InputText("##text", row.hint.c_str(), &shown);
  if (!is_valid) {
    ImGui::PopStyleColor();
  }

  if (ImGui::IsItemActive()) {
    edited_id_ = id;
    edited_text_ = shown;
  }
  if (ImGui::IsItemDeactivated() && edited_id_ == id) {
    edited_id_ = 0;
    // Invalid text is dropped: the field shows the unchanged value again.
    if (ImGui::IsItemDeactivatedAfterEdit() && shown != GetValue(row)) {
      SetValue(row, shown);
    }
  }
}

void SettingsView::DrawRestartNotice() {
  const float height = S(60.0f);
  const float width = ImGui::GetWindowWidth();
  const float y = ImGui::GetWindowHeight() - height;
  const ImVec2 window = ImGui::GetWindowPos();
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(ImVec2(window.x, window.y + y),
                           ImVec2(window.x + width, window.y + y + height),
                           IM_COL32(0x23, 0x26, 0x2D, 0xFF), S(12.0f),
                           ImDrawFlags_RoundBottomRight);

  float text_end = width - S(kPageMargin);
#if XE_PLATFORM_WIN32
  shell::ButtonStyle style;
  style.background = shell::kColorAccent;
  style.hover = shell::kColorAccent;
  style.text = shell::kColorOnAccent;
  style.bold = true;
  const char* const button = Tr("Restart now");
  const ImVec2 size(
      std::max(S(120.0f), shell::FlatButtonSize(nullptr, button).x + S(8.0f)),
      S(36.0f));
  text_end -= size.x + S(12.0f);
  ImGui::SetCursorPos(
      ImVec2(text_end + S(12.0f), y + (height - size.y) * 0.5f));
  if (shell::FlatButton("##restart", nullptr, button, style, size)) {
    config::SaveConfig();
    Defer([this] { emulator_window_.Restart(); });
  }
#endif  // XE_PLATFORM_WIN32

  shell::DrawTextAt(
      draw_list,
      ImVec2(window.x + S(kPageMargin),
             window.y + y + (height - ImGui::GetTextLineHeight()) * 0.5f),
      shell::kColorText,
      IsTitleOpen() ? Tr("Saved. Restart XWK to use all the changes; the game "
                         "will be closed.")
                    : Tr("Saved. Restart XWK to use all the changes."),
      text_end - S(kPageMargin));
}

void SettingsView::DrawResetPopup() {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(20.0f), S(16.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(8.0f));
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f),
                          ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  const std::string title = std::string(Tr("Restore defaults?")) + kResetPopup;
  if (ImGui::BeginPopupModal(title.c_str(), nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoMove)) {
    ImGui::TextUnformatted(
        TrFormat("Every option of the {} page goes back to its default value.",
                 page(current_page_).name)
            .c_str());
    ImGui::Dummy(ImVec2(1.0f, S(14.0f)));
    shell::ButtonStyle primary;
    primary.background = shell::kColorAccent;
    primary.hover = shell::kColorAccent;
    primary.text = shell::kColorOnAccent;
    primary.bold = true;
    if (shell::FlatButton("##confirm", nullptr, Tr("Restore"), primary)) {
      ResetPage(current_page_);
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine(0.0f, S(8.0f));
    shell::ButtonStyle secondary;
    secondary.background = shell::kColorControl;
    if (shell::FlatButton("##cancel", nullptr, Tr("Cancel"), secondary) ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar(2);
}

}  // namespace app
}  // namespace xe
