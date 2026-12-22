/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_SETTINGS_VIEW_H_
#define XENIA_APP_SETTINGS_VIEW_H_

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "third_party/imgui/imgui.h"
#include "xenia/app/kinect_check_panel.h"
#include "xenia/kernel/xconfig.h"

namespace xe {
namespace app {

class EmulatorWindow;

// The settings screen, drawn over the main window: the options of the config
// file, the settings of the emulated console, and the tools that used to be in
// the menu bar, in categories.
class SettingsView {
 public:
  enum class Page {
    kGeneral,
    kKinect,
    kGraphics,
    kAudio,
    kControls,
    kShortcuts,
    kConsole,
    kContent,
    kDiagnostics,
    kAllOptions,
    kHelp,
    kCount,
  };

  explicit SettingsView(EmulatorWindow& emulator_window);
  ~SettingsView();

  void Open(Page page);
  // Also turns the Kinect check off, waiting for it if a game needs the camera.
  void Close(bool wait_for_kinect = false);
  bool is_open() const { return is_open_; }

  // Turns on the Kinect check in the Kinect page.
  void StartKinectCheck();

  // Draws the screen centered in the current ImGui window, that covers the
  // main window.
  void Draw();

 private:
  // When a change of an option has an effect.
  enum class Applies {
    kNow,
    kNextGame,
    kNextStart,
    // Can't be changed while a game runs.
    kWhenStopped,
  };

  enum class RowKind {
    kSwitch,
    kChoice,
    kSlider,
    kText,
    kPath,
    kButton,
    // A name with a key; editable if it has a variable.
    kKey,
  };

  struct Option {
    std::string value;
    std::string label;
  };

  // A line of the screen: a config variable, a value accessed with functions,
  // or an action.
  struct Row {
    RowKind kind = RowKind::kSwitch;
    std::string label;
    std::string description;
    // Config variable, and another one that always has the same value.
    std::string variable;
    std::string twin_variable;
    Applies applies = Applies::kNow;

    std::vector<Option> options;
    double minimum = 0.0;
    double maximum = 1.0;
    // printf format of the slider value, that is an integer if whole.
    std::string format;
    bool whole = false;
    std::string hint;
    // For kPath, a folder rather than a file.
    bool folder = false;
    // Text of the button, or the key.
    std::string text;

    // Replace the access to the variable.
    std::function<std::string()> get;
    std::function<void(const std::string&)> set;
    // After a change.
    std::function<void()> changed;
    std::function<void()> action;
    std::function<bool()> enabled;
  };

  struct Section {
    std::string title;
    std::vector<Row> rows;
  };

  struct PageContent {
    const char* name;
    const char* icon;
    std::vector<Section> sections;
  };

  static Row MakeRow(RowKind kind, std::string label, std::string description,
                     std::string variable, Applies applies);
  static Row SwitchRow(std::string label, std::string description,
                       std::string variable, Applies applies = Applies::kNow);
  static Row ChoiceRow(std::string label, std::string description,
                       std::string variable, std::vector<Option> options,
                       Applies applies = Applies::kNow);
  static Row SliderRow(std::string label, std::string description,
                       std::string variable, double minimum, double maximum,
                       std::string format, bool whole,
                       Applies applies = Applies::kNow);
  static Row TextRow(std::string label, std::string description,
                     std::string variable, std::string hint = "",
                     Applies applies = Applies::kNow);
  static Row PathRow(std::string label, std::string description,
                     std::string variable, bool folder, std::string hint,
                     Applies applies = Applies::kNow);
  static Row ButtonRow(std::string label, std::string description,
                       std::string text, std::function<void()> action);
  static Row KeyRow(std::string label, std::string key,
                    std::string variable = "");
  // Row for a flag of the console settings.
  template <typename T>
  Row FlagRow(std::string label, std::string description, xe::be<T>& field,
              uint32_t flag);
  // Row for a number of the console settings, with the options as decimals.
  template <typename T>
  Row FieldRow(std::string label, xe::be<T>& field,
               std::vector<Option> options);
  template <size_t kSize>
  Row BytesRow(std::string label, std::array<uint8_t, kSize>& bytes);

  PageContent& page(Page page) { return pages_[size_t(page)]; }
  // Again when the language changes.
  void BuildPages();
  void TranslatePages();
  void BuildGeneral();
  void BuildKinect();
  void BuildGraphics();
  void BuildAudio();
  void BuildControls();
  void BuildShortcuts();
  void BuildConsole();
  void BuildContent();
  void BuildDiagnostics();
  void BuildHelp();
  // Every option that has no place in another page.
  void BuildAllOptions();

  bool IsTitleOpen() const;
  // After the current frame, for what may show other windows.
  void Defer(std::function<void()> function);
  void LoadConsoleSettings();
  void SaveConsoleSettings();

  std::string GetValue(const Row& row) const;
  void SetValue(const Row& row, const std::string& value);
  void NoteRestart(const std::string& variable, const std::string& old_value);
  void ResetPage(Page page);
  void BrowsePath(const Row& row);

  void SelectPage(Page page);
  void DrawSidebar(ImVec2 size);
  void DrawHeader();
  void DrawPage(Page page, const std::string& filter);
  // Returns the number of sections shown.
  int DrawSections(const PageContent& content, const std::string& filter);
  void DrawRow(const Row& row, float width, ImDrawFlags corners, bool divider);
  void DrawKeyRows(const std::vector<const Row*>& rows, float width);
  void DrawControl(const Row& row, float width);
  void DrawTextControl(const Row& row, float width);
  static float ControlWidth(const Row& row);
  void DrawRestartNotice();
  void DrawResetPopup();

  EmulatorWindow& emulator_window_;

  bool is_open_ = false;
  bool was_popup_open_ = false;
  bool scroll_to_top_ = false;
  bool save_pending_ = false;
  Page current_page_ = Page::kGeneral;
  std::string search_;

  std::vector<PageContent> pages_;
  KinectCheckPanel kinect_check_;

  kernel::XConfigData console_settings_{};

  // The text field being edited.
  ImGuiID edited_id_ = 0;
  std::string edited_text_;

  // Values at the start of the variables that are only read there, for the
  // ones changed since.
  std::map<std::string, std::string> start_values_;
};

}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_SETTINGS_VIEW_H_
