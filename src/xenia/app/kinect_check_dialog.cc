/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/kinect_check_dialog.h"

#include "xenia/config.h"
#include "xenia/kernel/kinect/nui_hle.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "third_party/imgui/imgui.h"
#include "xenia/base/cvar.h"
#include "xenia/base/logging.h"

DECLARE_string(kinect);

namespace xe {
namespace app {

using kernel::kinect::kBones;
using kernel::kinect::kImageHeight;
using kernel::kinect::kImageWidth;
using kernel::kinect::Joint;
using kernel::kinect::SensorImages;
using kernel::kinect::Skeleton;
using kernel::kinect::SkeletonSource;

namespace {

// Silhouette colors per player index, as bright as the games draw them.
constexpr uint8_t kPlayerColors[7][3] = {
    {0, 0, 0},     {85, 255, 0},  {0, 200, 255}, {255, 60, 200},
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

}  // namespace

KinectCheckDialog::KinectCheckDialog(ui::ImGuiDrawer* imgui_drawer,
                                     std::function<void()> on_closed)
    : ui::ImGuiDialog(imgui_drawer), on_closed_(std::move(on_closed)) {
  // Start with the sensor the games get: the camera with kinect=real.
  StartSensor(cvars::kinect == "real" || cvars::kinect == "auto");
}

KinectCheckDialog::~KinectCheckDialog() { StopSensor(); }

void KinectCheckDialog::StartSensor(bool real) {
  StopSensor();
  want_real_ = real;
  status_ = real ? "Starting the Kinect 360..." : "Starting the emulated player...";
  starting_ = std::async(std::launch::async, [real] {
    return real ? kernel::kinect::CreateRealSource()
                : kernel::kinect::CreateStandingSource();
  });
}

void KinectCheckDialog::SetGameSensor(bool real) {
  kernel::kinect::SetModeSetting(real ? "auto" : "idle");
  config::SaveConfig();
  XELOGI("Kinect check: games will get {}",
         real ? "the Kinect 360 (kinect = auto)"
              : "the emulated player (kinect = idle)");
}

void KinectCheckDialog::StopSensor() {
  if (starting_.valid()) {
    source_ = starting_.get();
  }
  if (source_) {
    // The real source turns the camera off in its destructor.
    source_.reset();
    XELOGI("Kinect check: sensor stopped");
  }
  skeletons_.clear();
  shown_sequence_ = UINT64_MAX;
}

bool KinectCheckDialog::SensorReady() {
  if (starting_.valid() && starting_.wait_for(std::chrono::seconds(0)) ==
                               std::future_status::ready) {
    source_ = starting_.get();
    if (!source_) {
      status_ =
          "Kinect 360 not found. Check that it is plugged in (USB and power) "
          "and uses the WinUSB driver; the log has the details.";
    } else if (source_->is_real()) {
      status_ = "Kinect 360 connected.";
    } else {
      status_ = "Emulated player (no camera).";
    }
    XELOGI("Kinect check: {}", status_);
  }
  return source_ != nullptr;
}

bool KinectCheckDialog::UploadTexture(
    std::unique_ptr<ui::ImmediateTexture>& texture,
    const std::vector<uint8_t>& rgba) {
  ui::ImmediateDrawer* drawer = imgui_drawer()->immediate_drawer();
  if (!drawer) return false;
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

void KinectCheckDialog::UpdateTextures() {
  skeletons_ = source_->Latest();
  // Textures belong to the drawer that made them; it changes with the
  // presenter.
  ui::ImmediateDrawer* drawer = imgui_drawer()->immediate_drawer();
  if (drawer != texture_drawer_) {
    camera_texture_.reset();
    silhouette_texture_.reset();
    texture_drawer_ = drawer;
    shown_sequence_ = UINT64_MAX;
  }
  const std::shared_ptr<const SensorImages> images = source_->LatestImages();
  if (!images || images->sequence == shown_sequence_) return;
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
    const uint8_t player = have_player ? std::min<uint8_t>(images->player[i], 6) : 0;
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

void KinectCheckDialog::DrawImage(View view) {
  const ImVec2 size{float(kImageWidth), float(kImageHeight)};
  ui::ImmediateTexture* texture = view == View::kCamera
                                      ? camera_texture_.get()
                                      : silhouette_texture_.get();
  if (!texture) {
    ImGui::Dummy(size);
    const ImVec2 p = ImGui::GetItemRectMin();
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 12, p.y + 12),
                                        IM_COL32(200, 200, 200, 255),
                                        "Waiting for the first image...");
    return;
  }
  ImGui::Image(reinterpret_cast<ImTextureID>(texture), size);
  if (view != View::kCamera) return;

  // The skeleton over the camera image: green = tracked, yellow = inferred.
  const ImVec2 origin = ImGui::GetItemRectMin();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (const Skeleton& s : skeletons_) {
    ImVec2 points[kernel::kinect::kJointCount];
    for (uint32_t j = 0; j < kernel::kinect::kJointCount; j++) {
      float u = 0, v = 0;
      if (s.joints[j].z > 0.1f) source_->ToImage(s.joints[j], u, v);
      points[j] = ImVec2(origin.x + u, origin.y + v);
    }
    for (const auto& bone : kBones) {
      const bool tracked =
          s.joint_tracked[bone[0]] && s.joint_tracked[bone[1]];
      draw->AddLine(points[bone[0]], points[bone[1]],
                    tracked ? IM_COL32(80, 255, 80, 255)
                            : IM_COL32(255, 210, 60, 255),
                    3.0f);
    }
    for (uint32_t j = 0; j < kernel::kinect::kJointCount; j++) {
      draw->AddCircleFilled(points[j], j == kHead ? 7.0f : 4.5f,
                            s.joint_tracked[j] ? IM_COL32(255, 255, 255, 255)
                                               : IM_COL32(255, 210, 60, 255));
    }
  }
}

void KinectCheckDialog::DrawFraming() {
  ImGui::Separator();
  if (skeletons_.empty()) {
    ImGui::TextColored(kWarn,
                       "Nobody tracked: stand in front of the sensor, facing "
                       "it, with the whole body in view.");
    return;
  }
  const Skeleton& s = skeletons_[0];
  ImGui::TextColored(kGood, "Player tracked (%zu in view).", skeletons_.size());

  const float distance = s.joints[kHipCenter].z;
  if (distance < kNearest) {
    ImGui::TextColored(kWarn, "Distance: %.1f m - too close, step back.",
                       distance);
  } else if (distance > kFarthest) {
    ImGui::TextColored(kWarn, "Distance: %.1f m - too far, come closer.",
                       distance);
  } else {
    ImGui::TextColored(kGood, "Distance: %.1f m - good (%.1f to %.1f m).",
                       distance, kNearest, kFarthest);
  }

  float u, v;
  source_->ToImage(s.joints[kHead], u, v);
  const bool head_in = v >= 8.0f;
  float ul, vl, ur, vr;
  source_->ToImage(s.joints[kFootLeft], ul, vl);
  source_->ToImage(s.joints[kFootRight], ur, vr);
  const float bottom = kImageHeight - 8.0f;
  const bool feet_in = vl <= bottom && vr <= bottom &&
                       s.joint_tracked[kFootLeft] && s.joint_tracked[kFootRight];
  if (head_in && feet_in) {
    ImGui::TextColored(kGood, "Head and feet in view.");
  } else if (!head_in && !feet_in) {
    ImGui::TextColored(kWarn,
                       "Head and feet cut off: step back from the sensor.");
  } else if (!head_in) {
    ImGui::TextColored(kWarn,
                       "Head cut off: tilt the sensor up, or step back.");
  } else {
    ImGui::TextColored(kWarn,
                       "Feet cut off: tilt the sensor down, or step back.");
  }

  float hu, hv;
  source_->ToImage(s.joints[kHipCenter], hu, hv);
  const float offset = (hu - kImageWidth * 0.5f) / (kImageWidth * 0.5f);
  if (std::fabs(offset) > 0.25f) {
    // Image left is the player's right: the camera faces the player.
    ImGui::TextColored(kWarn, "Off centre: move to your %s.",
                       offset < 0 ? "left" : "right");
  } else {
    ImGui::TextColored(kGood, "Centred.");
  }
}

void KinectCheckDialog::OnDraw(ImGuiIO& io) {
  ImGui::SetNextWindowPos(ImVec2(40, 40), ImGuiCond_FirstUseEver);
  bool open = true;
  if (ImGui::Begin("Check Kinect###xwk_kinect_check", &open,
                   ImGuiWindowFlags_NoCollapse |
                       ImGuiWindowFlags_AlwaysAutoResize)) {
    const bool ready = SensorReady();

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Source:");
    ImGui::SameLine();
    // The choice is also the sensor the games get (cvar "kinect", saved).
    if (ImGui::RadioButton("Kinect 360", want_real_) && !want_real_) {
      SetGameSensor(true);
      StartSensor(true);
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Emulated player", !want_real_) && want_real_) {
      SetGameSensor(false);
      StartSensor(false);
    }
    if (!ready && !starting_.valid() && want_real_) {
      ImGui::SameLine();
      if (ImGui::Button("Retry")) StartSensor(true);
    }
    ImGui::TextWrapped("%s", status_.c_str());

    if (ready) {
      UpdateTextures();
      if (ImGui::BeginTabBar("##kinect_views")) {
        if (ImGui::BeginTabItem("Camera and skeleton")) {
          DrawImage(View::kCamera);
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Silhouettes")) {
          DrawImage(View::kSilhouette);
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
      }
      DrawFraming();
    } else if (starting_.valid()) {
      ImGui::TextUnformatted("Loading the pose model and opening the camera...");
    }
    ImGui::TextDisabled(
        "The sensor is turned off when this window closes or a game starts.");
  }
  ImGui::End();

  if (!open) {
    StopSensor();
    Close();
    if (on_closed_) on_closed_();
  }
}

}  // namespace app
}  // namespace xe
