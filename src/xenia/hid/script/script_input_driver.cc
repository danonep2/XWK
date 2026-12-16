/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "xenia/base/cvar.h"
#include "xenia/base/logging.h"
#include "xenia/hid/input_driver.h"
#include "xenia/hid/script/script_hid.h"
#include "xenia/ui/virtual_key.h"

DEFINE_string(press, "",
              "Debug: a virtual controller on user 0 presses buttons at the "
              "given seconds after start, e.g. \"30:start,38:a,41:right\". "
              "Buttons: a b x y start back up down left right lb rb.",
              "HID");

namespace xe {
namespace hid {
namespace script {

namespace {

constexpr double kHoldSeconds = 0.15;

struct Button {
  const char* name;
  uint16_t bit;
  ui::VirtualKey key;
};

constexpr Button kButtons[] = {
    {"a", X_INPUT_GAMEPAD_A, ui::VirtualKey::kXInputPadA},
    {"b", X_INPUT_GAMEPAD_B, ui::VirtualKey::kXInputPadB},
    {"x", X_INPUT_GAMEPAD_X, ui::VirtualKey::kXInputPadX},
    {"y", X_INPUT_GAMEPAD_Y, ui::VirtualKey::kXInputPadY},
    {"start", X_INPUT_GAMEPAD_START, ui::VirtualKey::kXInputPadStart},
    {"back", X_INPUT_GAMEPAD_BACK, ui::VirtualKey::kXInputPadBack},
    {"up", X_INPUT_GAMEPAD_DPAD_UP, ui::VirtualKey::kXInputPadDpadUp},
    {"down", X_INPUT_GAMEPAD_DPAD_DOWN, ui::VirtualKey::kXInputPadDpadDown},
    {"left", X_INPUT_GAMEPAD_DPAD_LEFT, ui::VirtualKey::kXInputPadDpadLeft},
    {"right", X_INPUT_GAMEPAD_DPAD_RIGHT,
     ui::VirtualKey::kXInputPadDpadRight},
    {"lb", X_INPUT_GAMEPAD_LEFT_SHOULDER,
     ui::VirtualKey::kXInputPadLShoulder},
    {"rb", X_INPUT_GAMEPAD_RIGHT_SHOULDER,
     ui::VirtualKey::kXInputPadRShoulder},
};

struct Press {
  double time;
  const Button* button;
};

class ScriptInputDriver final : public InputDriver {
 public:
  ScriptInputDriver(xe::ui::Window* window, size_t window_z_order,
                    std::vector<Press> presses)
      : InputDriver(window, window_z_order),
        presses_(std::move(presses)),
        start_(std::chrono::steady_clock::now()) {}

  X_STATUS Setup() override { return X_STATUS_SUCCESS; }

  X_RESULT GetCapabilities(uint32_t user_index, uint32_t flags,
                           X_INPUT_CAPABILITIES* out_caps) override {
    Trace("GetCapabilities", user_index);
    if (user_index != 0) return X_ERROR_DEVICE_NOT_CONNECTED;
    std::memset(out_caps, 0, sizeof(*out_caps));
    out_caps->type = 0x01;      // XINPUT_DEVTYPE_GAMEPAD
    out_caps->sub_type = 0x01;  // XINPUT_DEVSUBTYPE_GAMEPAD
    out_caps->gamepad.buttons = 0xFFFF;
    out_caps->gamepad.left_trigger = 0xFF;
    out_caps->gamepad.right_trigger = 0xFF;
    return X_ERROR_SUCCESS;
  }

  X_RESULT GetState(uint32_t user_index, X_INPUT_STATE* out_state) override {
    Trace("GetState", user_index);
    if (user_index != 0) return X_ERROR_DEVICE_NOT_CONNECTED;
    std::lock_guard<std::mutex> lock(mutex_);
    const uint16_t buttons = Held(Now());
    if (buttons != last_buttons_) {
      last_buttons_ = buttons;
      packet_++;
    }
    std::memset(out_state, 0, sizeof(*out_state));
    out_state->packet_number = packet_;
    out_state->gamepad.buttons = buttons;
    return X_ERROR_SUCCESS;
  }

  X_RESULT SetState(uint32_t user_index,
                    X_INPUT_VIBRATION* vibration) override {
    return user_index == 0 ? X_ERROR_SUCCESS : X_ERROR_DEVICE_NOT_CONNECTED;
  }

  // Keystroke events in time order: event 2k = press k down, 2k+1 = up.
  X_RESULT GetKeystroke(uint32_t user_index, uint32_t flags,
                        X_INPUT_KEYSTROKE* out_keystroke) override {
    Trace("GetKeystroke", user_index);
    if (user_index != 0 && user_index != 0xFF) {
      return X_ERROR_DEVICE_NOT_CONNECTED;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    const double t = Now();
    if (next_event_ >= presses_.size() * 2) return X_ERROR_EMPTY;
    const Press& p = presses_[next_event_ / 2];
    const bool up = next_event_ % 2 == 1;
    if (t < p.time + (up ? kHoldSeconds : 0.0)) return X_ERROR_EMPTY;
    next_event_++;
    if (!up) XELOGI("Script pad: {} at {:.1f} s", p.button->name, t);
    out_keystroke->virtual_key = uint16_t(p.button->key);
    out_keystroke->unicode = 0;
    out_keystroke->flags =
        up ? X_INPUT_KEYSTROKE_KEYUP : X_INPUT_KEYSTROKE_KEYDOWN;
    out_keystroke->user_index = 0;
    out_keystroke->hid_code = 0;
    return X_ERROR_SUCCESS;
  }

  InputType GetInputType() const override { return InputType::Controller; }

 private:
  // Logs the first call of each kind and user, then every 2000th.
  void Trace(const char* what, uint32_t user_index) {
    std::lock_guard<std::mutex> lock(trace_mutex_);
    uint32_t& n = trace_counts_[std::string(what) + std::to_string(user_index)];
    if (n++ % 2000 == 0) {
      XELOGI("Script pad: {}(user {}) call #{}", what, user_index, n);
    }
  }

  double Now() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                         start_)
        .count();
  }

  uint16_t Held(double t) const {
    uint16_t buttons = 0;
    for (const Press& p : presses_) {
      if (t >= p.time && t < p.time + kHoldSeconds) buttons |= p.button->bit;
    }
    return buttons;
  }

  std::mutex mutex_;
  std::mutex trace_mutex_;
  std::map<std::string, uint32_t> trace_counts_;
  std::vector<Press> presses_;
  std::chrono::steady_clock::time_point start_;
  size_t next_event_ = 0;
  uint16_t last_buttons_ = 0;
  uint32_t packet_ = 0;
};

std::vector<Press> ParsePresses(const std::string& text) {
  std::vector<Press> presses;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t end = text.find(',', pos);
    if (end == std::string::npos) end = text.size();
    const std::string item = text.substr(pos, end - pos);
    pos = end + 1;
    const size_t colon = item.find(':');
    if (colon == std::string::npos) continue;
    const double time = std::atof(item.substr(0, colon).c_str());
    const std::string name = item.substr(colon + 1);
    const Button* button = nullptr;
    for (const Button& b : kButtons) {
      if (name == b.name) button = &b;
    }
    if (!button) {
      XELOGW("Script pad: unknown button '{}'", name);
      continue;
    }
    presses.push_back({time, button});
  }
  std::sort(presses.begin(), presses.end(),
            [](const Press& a, const Press& b) { return a.time < b.time; });
  return presses;
}

}  // namespace

std::unique_ptr<InputDriver> Create(xe::ui::Window* window,
                                    size_t window_z_order) {
  if (cvars::press.empty()) return nullptr;
  std::vector<Press> presses = ParsePresses(cvars::press);
  XELOGI("Script pad: {} presses on user 0", presses.size());
  return std::make_unique<ScriptInputDriver>(window, window_z_order,
                                             std::move(presses));
}

}  // namespace script
}  // namespace hid
}  // namespace xe
