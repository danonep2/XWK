/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/kinect_check_panel.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "third_party/imgui/imgui.h"
#include "xenia/app/shell_widgets.h"
#include "xenia/base/cvar.h"
#include "xenia/base/i18n.h"
#include "xenia/base/logging.h"

DECLARE_string(kinect);

namespace xe {
namespace app {

using kernel::kinect::Joint;
using kernel::kinect::kBones;
using kernel::kinect::kImageHeight;
using kernel::kinect::kImageWidth;
using kernel::kinect::SensorImages;
using kernel::kinect::Skeleton;
using kernel::kinect::SkeletonSource;

namespace {

// Silhouette colors per player index, as bright as the games draw them.
constexpr uint8_t kPlayerColors[7][3] = {
    {0, 0, 0},     {85, 255, 0},  {0, 200, 255},   {255, 60, 200},
    {255, 150, 0}, {255, 230, 0}, {120, 120, 255},
};

// Joint indices used for framing.
constexpr uint32_t kHipCenter = 0;
constexpr uint32_t kHead = 3;
constexpr uint32_t kFootLeft = 15;
constexpr uint32_t kFootRight = 19;

// Distances that work in Just Dance (metres from the sensor).
constexpr float kNearest = 1.5f;
constexpr float kFarthest = 3.5f;

const ImVec4 kGood(0.45f, 0.9f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.75f, 0.25f, 1.0f);

void ColoredText(const ImVec4& color, const std::string& text) {
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  ImGui::TextWrapped("%s", text.c_str());
  ImGui::PopStyleColor();
}

}  // namespace

KinectCheckPanel::KinectCheckPanel(ui::ImGuiDrawer* imgui_drawer)
    : imgui_drawer_(imgui_drawer) {}

KinectCheckPanel::~KinectCheckPanel() { Stop(true); }

void KinectCheckPanel::Start() {
  // The camera, unless the games get the emulated player.
  StartSensor(cvars::kinect == "real" || cvars::kinect == "auto");
}

void KinectCheckPanel::StartSensor(bool real) {
  Stop(true);
  on_ = true;
  want_real_ = real;
  status_ = real ? TrMark("Starting the Kinect 360...")
                 : TrMark("Starting the emulated player...");
  starting_ = std::async(std::launch::async, [real] {
    return real ? kernel::kinect::CreateRealSource()
                : kernel::kinect::CreateStandingSource();
  });
}

void KinectCheckPanel::Stop(bool wait) {
  if (stopping_.valid() && (wait || on_)) {
    stopping_.get();
  }
  if (!on_) {
    return;
  }
  on_ = false;
  // The real source turns the camera off in its destructor.
  if (starting_.valid()) {
    stopping_ = std::async(std::launch::async,
                           [starting = std::move(starting_)]() mutable {
                             starting.get().reset();
                             XELOGI("Kinect check: sensor stopped");
                           });
    if (wait) {
      stopping_.get();
    }
  } else if (source_) {
    source_.reset();
    XELOGI("Kinect check: sensor stopped");
  }
  skeletons_.clear();
  shown_sequence_ = UINT64_MAX;
}

bool KinectCheckPanel::SensorReady() {
  if (starting_.valid() && starting_.wait_for(std::chrono::seconds(0)) ==
                               std::future_status::ready) {
    source_ = starting_.get();
    if (!source_) {
      status_ = TrMark(
          "Kinect 360 not found. Check that it is plugged in (USB and power) "
          "and uses the WinUSB driver; the log has the details.");
    } else if (source_->is_real()) {
      status_ = TrMark("Kinect 360 connected.");
    } else {
      status_ = TrMark("Emulated player (no camera).");
    }
    XELOGI("Kinect check: {}", status_);
  }
  return source_ != nullptr;
}

bool KinectCheckPanel::UploadTexture(
    std::unique_ptr<ui::ImmediateTexture>& texture,
    const std::vector<uint8_t>& rgba) {
  ui::ImmediateDrawer* drawer = imgui_drawer_->immediate_drawer();
  if (!drawer) {
    return false;
  }
  if (texture &&
      drawer->UpdateTexture(texture.get(), 0, 0, kImageWidth, kImageHeight,
                            rgba.data(), kImageWidth * 4)) {
    return true;
  }
  texture = drawer->CreateTexture(kImageWidth, kImageHeight,
                                  ui::ImmediateTextureFilter::kLinear, false,
                                  rgba.data());
  return texture != nullptr;
}

void KinectCheckPanel::UpdateTextures() {
  skeletons_ = source_->Latest();
  // Textures belong to the drawer that made them; it changes with the
  // presenter.
  ui::ImmediateDrawer* drawer = imgui_drawer_->immediate_drawer();
  if (drawer != texture_drawer_) {
    camera_texture_.reset();
    silhouette_texture_.reset();
    texture_drawer_ = drawer;
    shown_sequence_ = UINT64_MAX;
  }
  const std::shared_ptr<const SensorImages> images = source_->LatestImages();
  if (!images || images->sequence == shown_sequence_) {
    return;
  }
  shown_sequence_ = images->sequence;

  const uint32_t n = kImageWidth * kImageHeight;
  const bool have_rgb = images->rgb.size() >= n * 3;
  const bool have_depth = images->depth.size() >= n;
  const bool have_player = images->player.size() >= n;
  camera_rgba_.resize(n * 4);
  silhouette_rgba_.resize(n * 4);
  for (uint32_t i = 0; i < n; i++) {
    uint8_t* c = &camera_rgba_[i * 4];
    if (have_rgb) {
      c[0] = images->rgb[i * 3 + 0];
      c[1] = images->rgb[i * 3 + 1];
      c[2] = images->rgb[i * 3 + 2];
    } else {
      c[0] = c[1] = c[2] = 0;
    }
    c[3] = 255;

    // Silhouettes over a dim depth image of the room, for framing.
    uint8_t* s = &silhouette_rgba_[i * 4];
    const uint8_t player =
        have_player ? std::min<uint8_t>(images->player[i], 6) : 0;
    if (player) {
      s[0] = kPlayerColors[player][0];
      s[1] = kPlayerColors[player][1];
      s[2] = kPlayerColors[player][2];
    } else {
      const uint16_t d = have_depth ? images->depth[i] : 0;
      const uint8_t g =
          d ? uint8_t(20 + 50 * (1.0f - std::min(d, uint16_t(4500)) / 4500.0f))
            : 8;
      s[0] = s[1] = s[2] = g;
    }
    s[3] = 255;
  }
  UploadTexture(camera_texture_, camera_rgba_);
  UploadTexture(silhouette_texture_, silhouette_rgba_);
}

void KinectCheckPanel::DrawImage(ImVec2 size) {
  ui::ImmediateTexture* texture = view_ == View::kCamera
                                      ? camera_texture_.get()
                                      : silhouette_texture_.get();
  if (!on_ || !source_ || !texture) {
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::Dummy(size);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(min, ImVec2(min.x + size.x, min.y + size.y),
                        shell::kColorWindow, shell::S(6.0f));
    const float icon_size = shell::S(56.0f);
    shell::DrawIcon(draw, shell::kIconPlayer,
                    ImVec2(min.x + (size.x - icon_size) * 0.5f,
                           min.y + (size.y - icon_size) * 0.5f),
                    icon_size, shell::kColorSwitchOff);
    return;
  }
  const float scale = size.x / float(kImageWidth);
  ImGui::Image(reinterpret_cast<ImTextureID>(texture), size);
  if (view_ != View::kCamera) {
    return;
  }

  // The skeleton over the camera image: green = tracked, yellow = inferred.
  const ImVec2 origin = ImGui::GetItemRectMin();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (const Skeleton& s : skeletons_) {
    ImVec2 points[kernel::kinect::kJointCount];
    for (uint32_t j = 0; j < kernel::kinect::kJointCount; j++) {
      float u = 0, v = 0;
      if (s.joints[j].z > 0.1f) {
        source_->ToImage(s.joints[j], u, v);
      }
      points[j] = ImVec2(origin.x + u * scale, origin.y + v * scale);
    }
    for (const auto& bone : kBones) {
      const bool tracked = s.joint_tracked[bone[0]] && s.joint_tracked[bone[1]];
      draw->AddLine(
          points[bone[0]], points[bone[1]],
          tracked ? IM_COL32(80, 255, 80, 255) : IM_COL32(255, 210, 60, 255),
          std::max(2.0f, 3.0f * scale));
    }
    for (uint32_t j = 0; j < kernel::kinect::kJointCount; j++) {
      draw->AddCircleFilled(points[j], (j == kHead ? 7.0f : 4.5f) * scale,
                            s.joint_tracked[j] ? IM_COL32(255, 255, 255, 255)
                                               : IM_COL32(255, 210, 60, 255));
    }
  }
}

void KinectCheckPanel::DrawFraming() {
  if (skeletons_.empty()) {
    ColoredText(kWarn,
                Tr("Nobody tracked: stand in front of the sensor, facing "
                   "it, with the whole body in view."));
    return;
  }
  const Skeleton& s = skeletons_[0];
  ColoredText(kGood,
              TrFormat("Player tracked ({} in view).", skeletons_.size()));

  const float distance = s.joints[kHipCenter].z;
  if (distance < kNearest) {
    ColoredText(kWarn, TrFormat("Distance: {:.1f} m - too close, step back.",
                                distance));
  } else if (distance > kFarthest) {
    ColoredText(kWarn, TrFormat("Distance: {:.1f} m - too far, come closer.",
                                distance));
  } else {
    ColoredText(kGood,
                TrFormat("Distance: {:.1f} m - good ({:.1f} to {:.1f} m).",
                         distance, kNearest, kFarthest));
  }

  float u, v;
  source_->ToImage(s.joints[kHead], u, v);
  const bool head_in = v >= 8.0f;
  float ul, vl, ur, vr;
  source_->ToImage(s.joints[kFootLeft], ul, vl);
  source_->ToImage(s.joints[kFootRight], ur, vr);
  const float bottom = kImageHeight - 8.0f;
  const bool feet_in = vl <= bottom && vr <= bottom &&
                       s.joint_tracked[kFootLeft] &&
                       s.joint_tracked[kFootRight];
  if (head_in && feet_in) {
    ColoredText(kGood, Tr("Head and feet in view."));
  } else if (!head_in && !feet_in) {
    ColoredText(kWarn, Tr("Head and feet cut off: step back from the sensor."));
  } else if (!head_in) {
    ColoredText(kWarn, Tr("Head cut off: tilt the sensor up, or step back."));
  } else {
    ColoredText(kWarn, Tr("Feet cut off: tilt the sensor down, or step back."));
  }

  float hu, hv;
  source_->ToImage(s.joints[kHipCenter], hu, hv);
  const float offset = (hu - kImageWidth * 0.5f) / (kImageWidth * 0.5f);
  if (std::fabs(offset) > 0.25f) {
    // Image left is the player's right: the camera faces the player.
    ColoredText(kWarn, offset < 0 ? Tr("Off centre: move to your left.")
                                  : Tr("Off centre: move to your right."));
  } else {
    ColoredText(kGood, Tr("Centred."));
  }
}

void KinectCheckPanel::Draw(float width) {
  const bool ready = on_ && SensorReady();
  if (ready) {
    UpdateTextures();
  }

  const float gap = shell::S(18.0f);
  // Half of the camera image size, or less in a narrow window.
  const float image_width = std::min(shell::S(320.0f), width * 0.5f);
  const ImVec2 image_size(image_width, std::round(image_width * 0.75f));

  ImGui::BeginGroup();
  DrawImage(image_size);
  ImGui::EndGroup();
  ImGui::SameLine(0.0f, gap);

  ImGui::BeginGroup();
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width - image_width - gap);
  shell::PushTitleFont(16.0f);
  ImGui::TextUnformatted(Tr("Check Kinect"));
  shell::PopFont();
  ImGui::PushStyleColor(ImGuiCol_Text, shell::kColorTextSoft);
  if (on_) {
    ImGui::TextWrapped("%s", Tr(status_));
  } else {
    ImGui::TextWrapped(
        "%s",
        Tr("See what the sensor sees, to place it and to frame the play area. "
           "It turns off when you leave this page or start a game."));
  }
  ImGui::PopStyleColor();
  ImGui::Dummy(ImVec2(0.0f, shell::S(4.0f)));

  shell::ButtonStyle style;
  style.background = shell::kColorControl;
  if (!on_) {
    shell::ButtonStyle primary;
    primary.background = shell::kColorAccent;
    primary.hover = shell::kColorAccent;
    primary.text = shell::kColorOnAccent;
    primary.bold = true;
    if (shell::FlatButton("##start", nullptr, Tr("Turn on sensor"), primary)) {
      Start();
    }
  } else {
    if (ready) {
      DrawFraming();
      ImGui::Dummy(ImVec2(0.0f, shell::S(4.0f)));
      const bool camera = view_ == View::kCamera;
      if (shell::FlatButton("##view", nullptr,
                            camera ? Tr("Show silhouettes") : Tr("Show camera"),
                            style)) {
        view_ = camera ? View::kSilhouette : View::kCamera;
      }
      ImGui::SameLine(0.0f, shell::S(8.0f));
    } else if (!starting_.valid()) {
      if (shell::FlatButton("##retry", nullptr, Tr("Try again"), style)) {
        Start();
      }
      ImGui::SameLine(0.0f, shell::S(8.0f));
    }
    if (shell::FlatButton("##stop", nullptr, Tr("Turn off"), style)) {
      Stop(false);
    }
  }
  ImGui::PopTextWrapPos();
  ImGui::EndGroup();
}

}  // namespace app
}  // namespace xe
