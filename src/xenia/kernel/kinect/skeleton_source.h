/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_KERNEL_KINECT_SKELETON_SOURCE_H_
#define XENIA_KERNEL_KINECT_SKELETON_SOURCE_H_

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace xe {
namespace kernel {
namespace kinect {

// Camera space of the Kinect, in metres: +x to the sensor's left, +y up,
// +z away from the sensor.
struct Joint {
  float x, y, z;
};

// Joint order: NUI_SKELETON_POSITION_INDEX of the Kinect SDK (hip centre,
// spine, shoulder centre, head, left arm 4..7, right arm 8..11, left leg
// 12..15, right leg 16..19).
constexpr uint32_t kJointCount = 20;

struct Skeleton {
  uint32_t tracking_id = 0;
  std::array<Joint, kJointCount> joints{};
  std::array<bool, kJointCount> joint_tracked{};
};

// One camera frame, 640x480, depth registered to the color image.
constexpr uint32_t kImageWidth = 640;
constexpr uint32_t kImageHeight = 480;

struct SensorImages {
  uint64_t sequence = 0;          // grows with every new camera frame
  std::vector<uint8_t> rgb;       // R, G, B per pixel; empty = no color image
  std::vector<uint16_t> depth;    // millimetres, 0 = no reading
  std::vector<uint8_t> player;    // 0 = nobody, n = skeleton slot n - 1
};

// Produces the players in front of the sensor.
class SkeletonSource {
 public:
  virtual ~SkeletonSource() = default;
  // The latest skeletons (up to 6), thread-safe.
  virtual std::vector<Skeleton> Latest() = 0;
  // The latest camera images, or null when there are none yet. Thread-safe.
  virtual std::shared_ptr<const SensorImages> LatestImages() = 0;
  virtual bool is_real() const = 0;
};

// One player standing still 2.5 m in front of the sensor (cvar
// kinect_motion=wave makes both arms swing up and down once per second).
std::unique_ptr<SkeletonSource> CreateStandingSource();

// A Kinect 360 on USB with the pose estimated on the PC. Null when the sensor
// or the pose model is not available.
std::unique_ptr<SkeletonSource> CreateRealSource();

}  // namespace kinect
}  // namespace kernel
}  // namespace xe

#endif  // XENIA_KERNEL_KINECT_SKELETON_SOURCE_H_
