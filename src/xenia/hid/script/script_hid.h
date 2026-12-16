/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_HID_SCRIPT_SCRIPT_HID_H_
#define XENIA_HID_SCRIPT_SCRIPT_HID_H_

#include <memory>

#include "xenia/hid/input_system.h"

namespace xe {
namespace hid {
namespace script {

// A virtual controller on user 0 that presses buttons at given times (cvar
// "press", e.g. "30:start,38:a,41:right"). Null when the cvar is empty.
// Meant for unattended tests.
std::unique_ptr<InputDriver> Create(xe::ui::Window* window,
                                    size_t window_z_order);

}  // namespace script
}  // namespace hid
}  // namespace xe

#endif  // XENIA_HID_SCRIPT_SCRIPT_HID_H_
