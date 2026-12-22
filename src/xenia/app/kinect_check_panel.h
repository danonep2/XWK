/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_KINECT_CHECK_PANEL_H_
#define XENIA_APP_KINECT_CHECK_PANEL_H_

#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

#include "xenia/kernel/kinect/skeleton_source.h"
#include "xenia/ui/imgui_drawer.h"

namespace xe {
namespace app {

// Settings > Kinect: shows what the sensor sees while no game runs, to check
// the connection and to frame the play area: the camera with the tracked
// skeleton, and the player silhouettes as the games draw them.
class KinectCheckPanel {
 public:
  explicit KinectCheckPanel(ui::ImGuiDrawer* imgui_drawer);
  ~KinectCheckPanel();

  // Turns on the sensor the games get.
  void Start();
  // Turns the sensor off. With wait, returns when a game can take the camera;
  // without it, a sensor that is still starting is stopped in the background.
  void Stop(bool wait);
  // On, or starting.
  bool is_on() const { return on_; }

  // Draws the controls, the image and the framing hints, width wide.
  void Draw(float width);

 private:
  enum class View { kCamera, kSilhouette };

  void StartSensor(bool real);
  bool SensorReady();
  void UpdateTextures();
  bool UploadTexture(std::unique_ptr<ui::ImmediateTexture>& texture,
                     const std::vector<uint8_t>& rgba);
  void DrawImage(ImVec2 size);
  void DrawFraming();

  ui::ImGuiDrawer* imgui_drawer_;

  bool on_ = false;
  bool want_real_ = true;
  View view_ = View::kCamera;
  std::future<std::unique_ptr<kernel::kinect::SkeletonSource>> starting_;
  std::unique_ptr<kernel::kinect::SkeletonSource> source_;
  // Stopping in the background.
  std::future<void> stopping_;
  // In English; translated when drawn.
  const char* status_ = "";

  ui::ImmediateDrawer* texture_drawer_ = nullptr;
  std::unique_ptr<ui::ImmediateTexture> camera_texture_;
  std::unique_ptr<ui::ImmediateTexture> silhouette_texture_;
  std::vector<uint8_t> camera_rgba_;
  std::vector<uint8_t> silhouette_rgba_;
  uint64_t shown_sequence_ = UINT64_MAX;
  std::vector<kernel::kinect::Skeleton> skeletons_;
};

}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_KINECT_CHECK_PANEL_H_
