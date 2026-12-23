/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2026 Xenia Canary. All rights reserved.                          *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_APU_NOP_AUDIO_DRIVER_H_
#define XWK_APU_NOP_AUDIO_DRIVER_H_

#include "xwk/apu/audio_driver.h"
#include "xwk/base/threading.h"

namespace xe {
namespace apu {
namespace nop {

// Accepts frames and discards them. The audio worker paces the guest's
// callbacks itself and uses the semaphore only as back-pressure, so a frame
// is released as soon as it is submitted.
class NopAudioDriver : public AudioDriver {
 public:
  explicit NopAudioDriver(xe::threading::Semaphore* semaphore);
  ~NopAudioDriver() override;

  bool Initialize() override;
  void SubmitFrame(float* frame) override;
  void Pause() override {}
  void Resume() override {}
  void SetVolume(float volume) override {}
  void Shutdown() override {}

 private:
  xe::threading::Semaphore* semaphore_ = nullptr;
};

}  // namespace nop
}  // namespace apu
}  // namespace xe

#endif  // XWK_APU_NOP_AUDIO_DRIVER_H_
