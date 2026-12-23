/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2026 Xenia Canary. All rights reserved.                          *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_HID_KEYBOARD_KEYBOARD_HID_H_
#define XWK_HID_KEYBOARD_KEYBOARD_HID_H_

#include <memory>

#include "xwk/hid/input_system.h"

namespace xe {
namespace hid {
namespace keyboard {

std::unique_ptr<InputDriver> Create(xe::ui::Window* window,
                                    size_t window_z_order);

}  // namespace keyboard
}  // namespace hid
}  // namespace xe

#endif  // XWK_HID_KEYBOARD_KEYBOARD_HID_H_
