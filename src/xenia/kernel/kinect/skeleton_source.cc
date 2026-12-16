/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/kernel/kinect/skeleton_source.h"

#include <chrono>
#include <cmath>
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
};

}  // namespace

std::unique_ptr<SkeletonSource> CreateStandingSource() {
  return std::make_unique<StandingSource>();
}

#if XWK_KINECT_REAL
namespace {

// A Kinect 360 on USB: the tracker thread estimates one person's pose from
// the color image and the registered depth (see src/xenia/kinect_real).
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
  bool is_real() const override { return true; }

 private:
  std::unique_ptr<kinect_real::Tracker> tracker_;
};

}  // namespace
#endif  // XWK_KINECT_REAL

std::unique_ptr<SkeletonSource> CreateRealSource() {
#if XWK_KINECT_REAL
  if (!kinect_real::RuntimeAvailable()) return nullptr;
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
