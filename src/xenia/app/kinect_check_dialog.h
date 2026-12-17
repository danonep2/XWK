/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_KINECT_CHECK_DIALOG_H_
#define XENIA_APP_KINECT_CHECK_DIALOG_H_

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

#include "xenia/kernel/kinect/skeleton_source.h"
#include "xenia/ui/imgui_dialog.h"
#include "xenia/ui/imgui_drawer.h"

namespace xe {
namespace app {

// Kinect > Check Kinect: shows what the sensor sees while no game runs, to
// check the connection and to frame the play area: the camera with the
// tracked skeleton, and the player silhouettes as the games draw them.
class KinectCheckDialog final : public ui::ImGuiDialog {
 public:
  // on_closed runs when the user closes the window (not on Close()).
  KinectCheckDialog(ui::ImGuiDrawer* imgui_drawer,
                    std::function<void()> on_closed);
  ~KinectCheckDialog() override;

  // Turns the sensor off now, so that a game can take the camera.
  void StopSensor();

 protected:
  void OnDraw(ImGuiIO& io) override;

 private:
  enum class View { kCamera, kSilhouette };

  void StartSensor(bool real);
  // Makes the games use the Kinect 360 (kinect = auto) or the emulated player.
  void SetGameSensor(bool real);
  bool SensorReady();
  void UpdateTextures();
  bool UploadTexture(std::unique_ptr<ui::ImmediateTexture>& texture,
                     const std::vector<uint8_t>& rgba);
  void DrawImage(View view);
  void DrawFraming();

  std::function<void()> on_closed_;

  bool want_real_ = true;
  std::future<std::unique_ptr<kernel::kinect::SkeletonSource>> starting_;
  std::unique_ptr<kernel::kinect::SkeletonSource> source_;
  std::string status_;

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

#endif  // XENIA_APP_KINECT_CHECK_DIALOG_H_
