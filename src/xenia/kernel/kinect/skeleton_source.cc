/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/kernel/kinect/skeleton_source.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string>

#include "xenia/base/cvar.h"
#include "xenia/base/logging.h"

#if XWK_KINECT_REAL
#include <atomic>
#include <thread>

#include "xenia/kinect_real/tracker.h"
#endif

DEFINE_string(kinect_motion, "",
              "Debug: movement of the emulated player. 'wave' swings both "
              "arms up and down once per second.",
              "Kinect");
DEFINE_bool(kinect_mirror, true,
            "Mirror the Kinect 360 camera images left to right before games "
            "get them (games expect a mirror view: the player's right hand on "
            "the right of the image).",
            "Kinect");

namespace xe {
namespace kernel {
namespace kinect {

namespace {

constexpr float kDepth = 2.5f;

// A person about 2.5 m in front of the sensor, standing with the arms down.
constexpr Joint kStandingPose[kJointCount] = {
    {0.00f, 0.05f, kDepth},           // 0 hip centre
    {0.00f, 0.15f, kDepth},           // 1 spine
    {0.00f, 0.50f, kDepth},           // 2 shoulder centre
    {0.00f, 0.68f, kDepth},           // 3 head
    {-0.18f, 0.45f, kDepth},          // 4 shoulder left
    {-0.22f, 0.18f, kDepth},          // 5 elbow left
    {-0.24f, -0.06f, kDepth - 0.02f}, // 6 wrist left
    {-0.25f, -0.14f, kDepth - 0.03f}, // 7 hand left
    {0.18f, 0.45f, kDepth},           // 8 shoulder right
    {0.22f, 0.18f, kDepth},           // 9 elbow right
    {0.24f, -0.06f, kDepth - 0.02f},  // 10 wrist right
    {0.25f, -0.14f, kDepth - 0.03f},  // 11 hand right
    {-0.10f, 0.00f, kDepth},          // 12 hip left
    {-0.11f, -0.42f, kDepth},         // 13 knee left
    {-0.12f, -0.82f, kDepth + 0.02f}, // 14 ankle left
    {-0.12f, -0.88f, kDepth - 0.08f}, // 15 foot left
    {0.10f, 0.00f, kDepth},           // 16 hip right
    {0.11f, -0.42f, kDepth},          // 17 knee right
    {0.12f, -0.82f, kDepth + 0.02f},  // 18 ankle right
    {0.12f, -0.88f, kDepth - 0.08f},  // 19 foot right
};

// Focal length of the 640x480 image (NUI's 285.63 for 320x240, doubled).
constexpr float kFocal = 571.26f;
constexpr uint16_t kWallDepth = 3800;  // mm, behind the emulated player

// The body as capsules between joints: joint a, joint b, radius in metres.
struct Limb {
  uint8_t a, b;
  float radius;
};
constexpr Limb kBody[] = {
    {3, 3, 0.11f},   {2, 3, 0.06f},   {2, 0, 0.16f},   {4, 8, 0.07f},
    {4, 5, 0.055f},  {5, 6, 0.05f},   {6, 7, 0.05f},   {8, 9, 0.055f},
    {9, 10, 0.05f},  {10, 11, 0.05f}, {12, 16, 0.11f}, {12, 13, 0.08f},
    {13, 14, 0.065f}, {14, 15, 0.05f}, {16, 17, 0.08f}, {17, 18, 0.065f},
    {18, 19, 0.05f},
};

// Draws the emulated player as player 1 over a plain wall: depth, player
// index and a flat-shaded color image.
void RenderPlayer(const Skeleton& s, SensorImages& out) {
  const uint32_t n = kImageWidth * kImageHeight;
  out.depth.assign(n, kWallDepth);
  out.player.assign(n, 0);
  out.rgb.resize(n * 3);
  for (uint32_t y = 0; y < kImageHeight; y++) {
    const uint8_t shade = uint8_t(70 + y * 40 / kImageHeight);
    for (uint32_t x = 0; x < kImageWidth; x++) {
      uint8_t* p = &out.rgb[(y * kImageWidth + x) * 3];
      p[0] = shade;
      p[1] = shade;
      p[2] = uint8_t(shade + 15);
    }
  }
  for (const Limb& limb : kBody) {
    const Joint& ja = s.joints[limb.a];
    const Joint& jb = s.joints[limb.b];
    const float ua = kImageWidth * 0.5f + ja.x * kFocal / ja.z;
    const float va = kImageHeight * 0.5f - ja.y * kFocal / ja.z;
    const float ub = kImageWidth * 0.5f + jb.x * kFocal / jb.z;
    const float vb = kImageHeight * 0.5f - jb.y * kFocal / jb.z;
    const float r = limb.radius * kFocal / ((ja.z + jb.z) * 0.5f);
    const int x0 = std::max(0, int(std::min(ua, ub) - r));
    const int x1 = std::min(int(kImageWidth) - 1, int(std::max(ua, ub) + r));
    const int y0 = std::max(0, int(std::min(va, vb) - r));
    const int y1 = std::min(int(kImageHeight) - 1, int(std::max(va, vb) + r));
    const float du = ub - ua, dv = vb - va;
    const float len2 = std::max(du * du + dv * dv, 1e-6f);
    for (int y = y0; y <= y1; y++) {
      for (int x = x0; x <= x1; x++) {
        // Distance from the pixel to the segment a-b.
        float t = ((x - ua) * du + (y - va) * dv) / len2;
        t = std::clamp(t, 0.0f, 1.0f);
        const float ex = x - (ua + t * du), ey = y - (va + t * dv);
        if (ex * ex + ey * ey > r * r) continue;
        const uint32_t i = y * kImageWidth + x;
        const uint16_t mm = uint16_t((ja.z + t * (jb.z - ja.z)) * 1000.0f);
        if (out.player[i] && out.depth[i] <= mm) continue;
        out.depth[i] = mm;
        out.player[i] = 1;
        uint8_t* p = &out.rgb[i * 3];
        p[0] = 200;
        p[1] = 160;
        p[2] = 120;
      }
    }
  }
}

class StandingSource : public SkeletonSource {
 public:
  StandingSource()
      : wave_(cvars::kinect_motion == "wave"),
        start_(std::chrono::steady_clock::now()) {}

  std::vector<Skeleton> Latest() override {
    Skeleton s;
    s.tracking_id = 1;
    for (uint32_t j = 0; j < kJointCount; j++) {
      s.joints[j] = Pose(j);
      s.joint_tracked[j] = true;
    }
    return {s};
  }

  // A new image at the sensor's 30 frames per second.
  std::shared_ptr<const SensorImages> LatestImages() override {
    const uint64_t sequence =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_)
            .count() /
        33;
    std::lock_guard<std::mutex> lock(images_mutex_);
    // The still pose looks the same in every frame: draw it once.
    if (!images_ || (wave_ && images_->sequence != sequence)) {
      auto images = std::make_shared<SensorImages>();
      RenderPlayer(Latest()[0], *images);
      images_ = std::move(images);
    }
    if (images_->sequence != sequence) {
      auto images = std::make_shared<SensorImages>(*images_);
      images->sequence = sequence;
      images_ = std::move(images);
    }
    return images_;
  }

  void ToImage(const Joint& joint, float& u, float& v) const override {
    u = kImageWidth * 0.5f + joint.x * kFocal / joint.z;
    v = kImageHeight * 0.5f - joint.y * kFocal / joint.z;
  }

  bool is_real() const override { return false; }

 private:
  Joint Pose(uint32_t j) const {
    Joint p = kStandingPose[j];
    if (!wave_) return p;
    const bool left = j >= 5 && j <= 7, right = j >= 9 && j <= 11;
    if (!left && !right) return p;
    const double t = std::chrono::duration<double>(
                         std::chrono::steady_clock::now() - start_)
                         .count();
    // 0 .. 160 degrees around the shoulder, in the frontal plane.
    const float a =
        float((1.0 - std::cos(t * 2.0 * 3.14159265)) * 0.5 * 2.8);
    const Joint s = kStandingPose[left ? 4 : 8];
    const float dx = p.x - s.x, dy = p.y - s.y;
    const float r = left ? -a : a;
    p.x = s.x + dx * std::cos(r) - dy * std::sin(r);
    p.y = s.y + dx * std::sin(r) + dy * std::cos(r);
    return p;
  }

  bool wave_;
  std::chrono::steady_clock::time_point start_;
  std::mutex images_mutex_;
  std::shared_ptr<SensorImages> images_;
};

}  // namespace

std::unique_ptr<SkeletonSource> CreateStandingSource() {
  return std::make_unique<StandingSource>();
}

#if XWK_KINECT_REAL
namespace {

// A Kinect 360 on USB: the tracker thread estimates one person's pose from
// the color image and the registered depth (see src/xenia/kinect_real).
// libfreenect gives the camera's own view; the console hands games a mirror
// view. Flips every row of the color, depth and player images.
void Mirror(SensorImages& images) {
  const uint32_t w = kImageWidth;
  for (uint32_t y = 0; y < kImageHeight; y++) {
    if (images.rgb.size() >= (y + 1) * w * 3) {
      uint8_t* row = &images.rgb[y * w * 3];
      for (uint32_t x = 0; x < w / 2; x++) {
        std::swap_ranges(row + x * 3, row + x * 3 + 3, row + (w - 1 - x) * 3);
      }
    }
    if (images.depth.size() >= (y + 1) * w) {
      std::reverse(images.depth.begin() + y * w, images.depth.begin() + (y + 1) * w);
    }
    if (images.player.size() >= (y + 1) * w) {
      std::reverse(images.player.begin() + y * w,
                   images.player.begin() + (y + 1) * w);
    }
  }
}

class RealSource : public SkeletonSource {
 public:
  explicit RealSource(std::unique_ptr<kinect_real::Tracker> tracker)
      : tracker_(std::move(tracker)) {}

  ~RealSource() override {
    // Stop the camera, but never hold the exit for long if USB hangs.
    kinect_real::Tracker* tracker = tracker_.release();
    std::atomic<bool> done{false};
    std::thread stopper([&] {
      tracker->Stop();
      done = true;
    });
    const auto limit =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(2000);
    while (!done && std::chrono::steady_clock::now() < limit) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (done) {
      stopper.join();
      delete tracker;
      XELOGI("Kinect: camera stopped");
    } else {
      stopper.detach();
      XELOGW("Kinect: the camera did not stop within 2 s");
    }
  }

  std::vector<Skeleton> Latest() override {
    const kinect_real::Skeleton s = tracker_->Latest();
    if (!s.tracked) return {};
    Skeleton out;
    out.tracking_id = s.personId;
    for (uint32_t j = 0; j < kJointCount; j++) {
      out.joints[j] = {s.joints[j].x, s.joints[j].y, s.joints[j].z};
      out.joint_tracked[j] = s.jointTracked[j];
    }
    return {out};
  }

  std::shared_ptr<const SensorImages> LatestImages() override {
    const auto images = tracker_->LatestImages();
    if (!images) return nullptr;
    std::lock_guard<std::mutex> lock(images_mutex_);
    if (!images_ || images_->sequence != images->seq) {
      auto out = std::make_shared<SensorImages>();
      out->sequence = images->seq;
      out->rgb = images->rgb;
      out->depth = images->depth;
      out->player = images->player;
      if (cvars::kinect_mirror) Mirror(*out);
      images_ = std::move(out);
    }
    return images_;
  }

  void ToImage(const Joint& joint, float& u, float& v) const override {
    kinect_real::CameraToPixel({joint.x, joint.y, joint.z}, u, v);
    if (cvars::kinect_mirror) u = float(kImageWidth - 1) - u;
  }

  bool is_real() const override { return true; }

 private:
  std::unique_ptr<kinect_real::Tracker> tracker_;
  std::mutex images_mutex_;
  std::shared_ptr<const SensorImages> images_;
};

}  // namespace
#endif  // XWK_KINECT_REAL

std::unique_ptr<SkeletonSource> CreateRealSource() {
#if XWK_KINECT_REAL
  if (!kinect_real::RuntimeAvailable()) return nullptr;
  if (!kinect_real::CameraPresent()) {
    XELOGI("Kinect: no Kinect 360 camera found on USB");
    return nullptr;
  }
  const std::wstring model = kinect_real::FindPoseModel();
  if (model.empty()) {
    XELOGW("Kinect: pose model rtmpose-m-halpe26-256x192.onnx not found");
    return nullptr;
  }
  auto tracker = std::make_unique<kinect_real::Tracker>();
  if (!tracker->Start(model)) {
    XELOGW("Kinect: the Kinect camera could not be started");
    return nullptr;
  }
  return std::make_unique<RealSource>(std::move(tracker));
#else
  XELOGW("Kinect: this build has no sensor support (deps/kinect missing)");
  return nullptr;
#endif
}

}  // namespace kinect
}  // namespace kernel
}  // namespace xe
