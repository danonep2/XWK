/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_SHELL_WIDGETS_H_
#define XENIA_APP_SHELL_WIDGETS_H_

#include <string>

#include "third_party/imgui/imgui.h"

namespace xe {
namespace ui {
class ImGuiDrawer;
}  // namespace ui
namespace app {
namespace shell {

// Colors of the main window and of the settings screen.
constexpr ImU32 kColorWindow = IM_COL32(0x14, 0x15, 0x18, 0xFF);
constexpr ImU32 kColorBar = IM_COL32(0x1A, 0x1B, 0x1F, 0xFF);
constexpr ImU32 kColorPanel = IM_COL32(0x17, 0x18, 0x1C, 0xFF);
constexpr ImU32 kColorSidebar = IM_COL32(0x1D, 0x1F, 0x24, 0xFF);
constexpr ImU32 kColorCard = IM_COL32(0x1F, 0x21, 0x26, 0xFF);
constexpr ImU32 kColorControl = IM_COL32(0x2A, 0x2D, 0x34, 0xFF);
constexpr ImU32 kColorControlHover = IM_COL32(0x3A, 0x3E, 0x48, 0xFF);
constexpr ImU32 kColorDivider = IM_COL32(0x2B, 0x2E, 0x35, 0xFF);
constexpr ImU32 kColorOutline = IM_COL32(0x3D, 0x41, 0x4B, 0xFF);
constexpr ImU32 kColorText = IM_COL32(0xEC, 0xEE, 0xF2, 0xFF);
constexpr ImU32 kColorTextSoft = IM_COL32(0xA9, 0xAE, 0xB9, 0xFF);
constexpr ImU32 kColorAccent = IM_COL32(0x2E, 0xA8, 0xE6, 0xFF);
constexpr ImU32 kColorAccentSoft = IM_COL32(0x24, 0x50, 0x6B, 0xFF);
constexpr ImU32 kColorOnAccent = IM_COL32(0x06, 0x20, 0x2E, 0xFF);
constexpr ImU32 kColorSwitchOff = IM_COL32(0x56, 0x5B, 0x67, 0xFF);
constexpr ImU32 kColorNotice = IM_COL32(0xE3, 0xB7, 0x65, 0xFF);

// Icons, as SVG path data in a 24x24 box, drawn as lines.
extern const char* const kIconFolder;
extern const char* const kIconRefresh;
extern const char* const kIconStop;
extern const char* const kIconCamera;
extern const char* const kIconFullscreen;
extern const char* const kIconSettings;
extern const char* const kIconClose;
extern const char* const kIconSearch;
extern const char* const kIconPlayer;
extern const char* const kIconKinect;
extern const char* const kIconDisplay;
extern const char* const kIconAudio;
extern const char* const kIconController;
extern const char* const kIconKeyboard;
extern const char* const kIconConsole;
extern const char* const kIconProfile;
extern const char* const kIconBug;
extern const char* const kIconList;
extern const char* const kIconInfo;

// Takes the text size and the fonts for S() and the functions below. Call it
// before drawing with them in each frame.
void BeginFrame(ui::ImGuiDrawer* drawer);

// A size designed for the default text size, scaled to the current one.
float S(float size);

// The font for everything drawn by the interface, titles and small text aside.
void PushTextFont();
void PushTitleFont(float size);
void PushSmallFont();
void PopFont();

void DrawIcon(ImDrawList* draw_list, const char* path, ImVec2 position,
              float size, ImU32 color);

// Text at a position, not wrapped, cut with an ellipsis at max_width.
void DrawTextAt(ImDrawList* draw_list, ImVec2 position, ImU32 color,
                const std::string& text, float max_width);

bool Switch(const char* id, bool on);
ImVec2 SwitchSize();

struct ButtonStyle {
  ImU32 background = 0;
  ImU32 hover = kColorControlHover;
  ImU32 text = kColorText;
  bool bold = false;
};
ImVec2 FlatButtonSize(const char* icon, const char* text);
// Either the icon or the text may be null. The size is FlatButtonSize if zero.
bool FlatButton(const char* id, const char* icon, const char* text,
                const ButtonStyle& style, ImVec2 size = ImVec2(0.0f, 0.0f));

// Shown while the mouse stays over the last item.
void ItemTooltip(const char* text);

// A text field that edits a std::string.
bool InputText(const char* id, const char* hint, std::string* text);

}  // namespace shell
}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_SHELL_WIDGETS_H_
