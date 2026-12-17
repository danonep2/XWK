/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_KERNEL_KINECT_NUI_HLE_H_
#define XENIA_KERNEL_KINECT_NUI_HLE_H_

#include <cstdint>

namespace xe {
namespace kernel {

class KernelState;
class UserModule;

namespace kinect {

// What the emulated Kinect reports to the game (cvar "kinect").
enum class Mode {
  kOff,    // No Kinect: the game's own NUI code runs and finds no sensor.
  kEmpty,  // A ready sensor with nobody in front of it.
  kIdle,   // One player standing still in front of the sensor (default).
  kReal,   // A real Kinect 360 on USB, with the pose estimated on the PC.
};

Mode GetMode();

// Bits of X_NUI_DEVICE_STATUS::status_bits for XamNuiGetDeviceStatus:
// bit 0 = connected, bit 1 = ready. 0 when the mode is kOff.
uint32_t DeviceStatusBits();

// Called when a title module has been loaded, before its code is compiled.
// Finds the statically linked NUI library in the image and, unless the mode is
// kOff, replaces its entry points with host implementations.
void OnModuleLoaded(KernelState* kernel_state, UserModule* module);

// Stops the skeleton source (turns the real camera off). Called when the
// emulation stops (Emulator::TerminateTitle) and when the kernel shuts down;
// the next NuiInitialize starts it again.
void Shutdown();

}  // namespace kinect
}  // namespace kernel
}  // namespace xe

#endif  // XENIA_KERNEL_KINECT_NUI_HLE_H_
