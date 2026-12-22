/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/shell_widgets.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <numbers>

#include "xenia/ui/imgui_drawer.h"

namespace xe {
namespace app {
namespace shell {

const char* const kIconFolder = "M3 6h6l2 2h10v11H3z";
const char* const kIconRefresh = "M19.5 14a8 8 0 1 1-1-6.5M19.5 3.5V8H15";
const char* const kIconStop = "M6 6h12v12H6z";
const char* const kIconCamera =
    "M4 8h4l1.5-2h5L16 8h4v11H4zM12 16.5a3 3 0 1 0 0-6 3 3 0 0 0 0 6z";
const char* const kIconFullscreen = "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5";
const char* const kIconSettings =
    "M4 7h8.5M17.5 7h2.5M4 17h2.5M11.5 17h8.5M15 9.5a2.5 2.5 0 1 0 0-5 2.5 2.5 "
    "0 0 0 0 5zM9 19.5a2.5 2.5 0 1 0 0-5 2.5 2.5 0 0 0 0 5z";
const char* const kIconClose = "M6 6l12 12M18 6L6 18";
const char* const kIconSearch =
    "M10.5 17a6.5 6.5 0 1 0 0-13 6.5 6.5 0 0 0 0 13zM20 20l-4.8-4.8";
const char* const kIconPlayer =
    "M12 6.5a2 2 0 1 0 0-4 2 2 0 0 0 0 4zM5 6l7 3 7-3M12 9v6M12 15l-4 6M12 "
    "15l4 6";
const char* const kIconKinect =
    "M3 8h18v5H3zM12 13v4M8 20h8l-1-3H9zM7 10.5h.01M12 10.5h.01M16 10.5h2";
const char* const kIconDisplay = "M3 5h18v12H3zM8 21h8M12 17v4";
const char* const kIconAudio =
    "M4 9v6h4l5 4V5L8 9zM16.5 9a4 4 0 0 1 0 6M19 6.5a8 8 0 0 1 0 11";
const char* const kIconController =
    "M7 8h10a4 4 0 0 1 4 4l.5 4a2.3 2.3 0 0 1-4.2 1.5L16 16H8l-1.3 1.5A2.3 "
    "2.3 0 0 1 2.5 16L3 12a4 4 0 0 1 4-4zM8 10.5v3M6.5 12h3M16 11h.01M17.5 "
    "13h.01";
const char* const kIconKeyboard =
    "M3 7h18v10H3zM7 10.5h.01M11 10.5h.01M15 10.5h.01M8 14h8";
const char* const kIconConsole = "M6 3h12v18H6zM6 8h12M12 17h.01M10 5.5h4";
const char* const kIconProfile =
    "M12 12a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM4 21a8 8 0 0 1 16 0";
const char* const kIconBug =
    "M9 3l1.5 2M15 3l-1.5 2M7 10a5 5 0 0 1 10 0v5a5 5 0 0 1-10 0zM3 8l4 "
    "2M21 8l-4 2M3 13h4M17 13h4M4 19l3.5-2M20 19l-3.5-2";
const char* const kIconList = "M4 6h16M4 12h16M4 18h16";
const char* const kIconInfo =
    "M12 21a9 9 0 1 0 0-18 9 9 0 0 0 0 18zM12 11v5M12 8h.01";

namespace {

// Text size the sizes passed to S() are designed for.
constexpr float kDesignFontSize = 14.0f;
constexpr float kIconBox = 24.0f;
// The size of a font in Dear ImGui is the height of its lines, larger than the
// letters are designed for.
constexpr float kTextScale = 1.28f;

float g_font_size = kDesignFontSize;
ImFont* g_title_font = nullptr;

// Converts an SVG elliptical arc with equal radii to line segments.
void AppendArc(ImVector<ImVec2>& points, ImVec2 from, float radius,
               bool large_arc, bool sweep, ImVec2 to) {
  const float dx = (from.x - to.x) * 0.5f;
  const float dy = (from.y - to.y) * 0.5f;
  const float half_chord_squared = dx * dx + dy * dy;
  if (half_chord_squared <= 0.0f) {
    return;
  }
  radius = std::max(radius, std::sqrt(half_chord_squared));
  float factor = std::sqrt(std::max(
      0.0f, (radius * radius - half_chord_squared) / half_chord_squared));
  if (large_arc == sweep) {
    factor = -factor;
  }
  const ImVec2 center(factor * dy + (from.x + to.x) * 0.5f,
                      -factor * dx + (from.y + to.y) * 0.5f);
  constexpr float kPi = std::numbers::pi_v<float>;
  const float start = std::atan2(from.y - center.y, from.x - center.x);
  float delta = std::atan2(to.y - center.y, to.x - center.x) - start;
  if (sweep && delta < 0.0f) {
    delta += 2.0f * kPi;
  } else if (!sweep && delta > 0.0f) {
    delta -= 2.0f * kPi;
  }
  const int segments = std::max(4, int(std::ceil(std::fabs(delta) * 6.0f)));
  for (int i = 1; i <= segments; ++i) {
    const float angle = start + delta * float(i) / float(segments);
    points.push_back(ImVec2(center.x + radius * std::cos(angle),
                            center.y + radius * std::sin(angle)));
  }
}

int ResizeStringCallback(ImGuiInputTextCallbackData* data) {
  if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
    auto* text = static_cast<std::string*>(data->UserData);
    text->resize(size_t(data->BufTextLen));
    data->Buf = text->data();
  }
  return 0;
}

}  // namespace

void BeginFrame(ui::ImGuiDrawer* drawer) {
  g_font_size = drawer->GetFontSize();
  g_title_font = drawer->GetTitleFont();
}

float S(float size) { return size * g_font_size / kDesignFontSize; }

void PushTitleFont(float size) {
  ImGui::PushFont(g_title_font, S(size * kTextScale));
}

void PushSmallFont() { ImGui::PushFont(nullptr, S(12.5f * kTextScale)); }

void PushTextFont() {
  ImGui::PushFont(nullptr, S(kDesignFontSize * kTextScale));
}

void PopFont() { ImGui::PopFont(); }

void DrawIcon(ImDrawList* draw_list, const char* path, ImVec2 position,
              float size, ImU32 color) {
  const float scale = size / kIconBox;
  const float thickness = std::max(1.2f, 1.7f * scale);

  ImVector<ImVec2> points;
  auto finish = [&](bool closed) {
    if (points.Size < 2) {
      points.clear();
      return;
    }
    // Lines of no length are dots.
    if (points.Size == 2 && std::fabs(points[0].x - points[1].x) +
                                    std::fabs(points[0].y - points[1].y) <
                                0.1f) {
      draw_list->AddCircleFilled(ImVec2(position.x + points[0].x * scale,
                                        position.y + points[0].y * scale),
                                 thickness * 0.65f, color);
      points.clear();
      return;
    }
    for (ImVec2& point : points) {
      point =
          ImVec2(position.x + point.x * scale, position.y + point.y * scale);
    }
    draw_list->AddPolyline(points.Data, points.Size, color, thickness,
                           closed ? ImDrawFlags_Closed : ImDrawFlags_None);
    points.clear();
  };

  const char* cursor = path;
  auto number = [&]() {
    while (*cursor == ' ' || *cursor == ',') {
      ++cursor;
    }
    char* end = nullptr;
    const float value = std::strtof(cursor, &end);
    // Always advance, so that invalid data can't loop forever.
    cursor = end != cursor ? end : cursor + (*cursor ? 1 : 0);
    return value;
  };

  ImVec2 current(0.0f, 0.0f);
  ImVec2 start(0.0f, 0.0f);
  char command = 0;
  while (*cursor) {
    if (*cursor == ' ') {
      ++cursor;
      continue;
    }
    if (std::isalpha(static_cast<unsigned char>(*cursor))) {
      command = *cursor++;
      if (command == 'z' || command == 'Z') {
        finish(true);
        current = start;
        continue;
      }
    }
    const bool relative = std::islower(static_cast<unsigned char>(command));
    const ImVec2 origin = relative ? current : ImVec2(0.0f, 0.0f);
    switch (std::toupper(static_cast<unsigned char>(command))) {
      case 'M':
        finish(false);
        current.x = origin.x + number();
        current.y = origin.y + number();
        start = current;
        points.push_back(current);
        // More pairs are lines.
        command = relative ? 'l' : 'L';
        continue;
      case 'L':
        current.x = origin.x + number();
        current.y = origin.y + number();
        break;
      case 'H':
        current.x = origin.x + number();
        break;
      case 'V':
        current.y = origin.y + number();
        break;
      case 'A': {
        const float radius = number();
        number();  // The other radius, the same.
        number();  // The rotation, without effect on a circle.
        const bool large_arc = number() != 0.0f;
        const bool sweep = number() != 0.0f;
        ImVec2 to;
        to.x = origin.x + number();
        to.y = origin.y + number();
        if (points.empty()) {
          points.push_back(current);
        }
        AppendArc(points, current, radius, large_arc, sweep, to);
        current = to;
        continue;
      }
      default:
        return;
    }
    if (points.empty()) {
      points.push_back(start);
    }
    points.push_back(current);
  }
  finish(false);
}

void DrawTextAt(ImDrawList* draw_list, ImVec2 position, ImU32 color,
                const std::string& text, float max_width) {
  if (max_width <= 0.0f) {
    return;
  }
  if (ImGui::CalcTextSize(text.c_str()).x <= max_width) {
    draw_list->AddText(position, color, text.c_str());
    return;
  }
  constexpr const char* kEllipsis = "...";
  const float available = max_width - ImGui::CalcTextSize(kEllipsis).x;
  const char* end = nullptr;
  ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(),
                                  std::max(0.0f, available), 0.0f, text.c_str(),
                                  nullptr, &end);
  draw_list->AddText(position, color,
                     (std::string(text.c_str(), end) + kEllipsis).c_str());
}

ImVec2 SwitchSize() { return ImVec2(S(42.0f), S(24.0f)); }

bool Switch(const char* id, bool on) {
  const ImVec2 size = SwitchSize();
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const bool pressed =
      ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const float radius = size.y * 0.5f;
  // GetColorU32 applies the transparency of disabled items.
  draw_list->AddRectFilled(
      min, ImVec2(min.x + size.x, min.y + size.y),
      ImGui::GetColorU32(on ? kColorAccent : kColorSwitchOff), radius);
  draw_list->AddCircleFilled(
      ImVec2(on ? min.x + size.x - radius : min.x + radius, min.y + radius),
      radius - S(3.0f), ImGui::GetColorU32(IM_COL32_WHITE));
  return pressed;
}

ImVec2 FlatButtonSize(const char* icon, const char* text) {
  const float icon_size = S(18.0f);
  float width = S(24.0f);
  if (icon) {
    width += icon_size;
  }
  if (text) {
    width += ImGui::CalcTextSize(text).x;
  }
  if (icon && text) {
    width += S(8.0f);
  }
  return ImVec2(std::ceil(width), S(34.0f));
}

bool FlatButton(const char* id, const char* icon, const char* text,
                const ButtonStyle& style, ImVec2 size) {
  if (style.bold) {
    ImGui::PushFont(g_title_font, 0.0f);
  }
  if (size.x <= 0.0f || size.y <= 0.0f) {
    size = FlatButtonSize(icon, text);
  }
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const bool pressed =
      ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  if (hovered || style.background) {
    draw_list->AddRectFilled(
        min, ImVec2(min.x + size.x, min.y + size.y),
        ImGui::GetColorU32(hovered ? style.hover : style.background), S(6.0f));
  }
  const ImU32 color = ImGui::GetColorU32(style.text);
  const float icon_size = S(18.0f);
  float content_width = 0.0f;
  if (icon) {
    content_width += icon_size;
  }
  if (text) {
    content_width += ImGui::CalcTextSize(text).x + (icon ? S(8.0f) : 0.0f);
  }
  float x = min.x + std::floor((size.x - content_width) * 0.5f);
  if (icon) {
    DrawIcon(draw_list, icon,
             ImVec2(x, min.y + std::floor((size.y - icon_size) * 0.5f)),
             icon_size, color);
    x += icon_size + S(8.0f);
  }
  if (text) {
    draw_list->AddText(
        ImVec2(x, min.y +
                      std::floor((size.y - ImGui::GetTextLineHeight()) * 0.5f)),
        color, text);
  }
  if (style.bold) {
    ImGui::PopFont();
  }
  return pressed;
}

void ItemTooltip(const char* text) {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(10.0f), S(8.0f)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(6.0f));
  ImGui::SetItemTooltip("%s", text);
  ImGui::PopStyleVar(2);
}

bool InputText(const char* id, const char* hint, std::string* text) {
  return ImGui::InputTextWithHint(id, hint, text->data(), text->capacity() + 1,
                                  ImGuiInputTextFlags_CallbackResize,
                                  ResizeStringCallback, text);
}

}  // namespace shell
}  // namespace app
}  // namespace xe
