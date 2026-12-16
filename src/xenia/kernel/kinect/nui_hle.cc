/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// High-level emulation of the Kinect NUI library.
//
// Xbox 360 Kinect games link Microsoft's NUI library into their own executable.
// On the console, NuiInitialize mounts the skeleton tracking databases from the
// disc and starts a worker that talks to the camera; the skeleton is computed
// inside the game. XWK instead recognizes the library's entry points in the
// loaded image (by masked-instruction signatures, see nui_signatures.cc) and
// replaces them with host code that produces the frames itself:
//
//   NuiInitialize(flags, ...)                        -> S_OK
//   NuiShutdown()                                    -> nothing
//   NuiSetFrameEndEvent(event, flags)                -> event signalled at 30 Hz
//   NuiSkeletonTrackingEnable(event, flags)          -> S_OK
//   NuiImageStreamOpen(type, res, flags, limit, event, *stream) -> S_OK
//   NuiImageStreamGetNextFrame(stream, timeout, **frame)        -> no data
//   NuiImageStreamReleaseFrame(stream, frame)                   -> S_OK
//   NuiSkeletonGetNextFrame(timeout, NUI_SKELETON_FRAME*)       -> a frame
//   NuiIdentityIdentify(tracking_id, flags, callback, context)  -> enrollment 0
//   NuiIdentityGetEnrollmentInformation(index, info)            -> user 0
//
// NUI_SKELETON_FRAME (2736 bytes, big-endian, Vector4 aligned to 16):
//   +0 s64 timestamp, +8 frame number, +12 flags, +16 floor clip plane,
//   +32 normal to gravity, +48 six NUI_SKELETON_DATA of 448 bytes:
//     +0 tracking state (2 = tracked), +4 tracking id, +8 enrollment index,
//     +12 user index, +16 position, +32 20 joint positions (Vector4, metres,
//     camera space), +352 20 joint tracking states, +432 quality flags.

#include "xenia/kernel/kinect/nui_hle.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "xenia/base/cvar.h"
#include "xenia/base/filesystem.h"
#include "xenia/base/logging.h"
#include "xenia/base/memory.h"
#include "xenia/cpu/function.h"
#include "xenia/cpu/processor.h"
#include "xenia/cpu/xex_module.h"
#include "xenia/kernel/kernel_state.h"
#include "xenia/kernel/kinect/nui_signatures.h"
#include "xenia/kernel/kinect/skeleton_source.h"
#include "xenia/kernel/user_module.h"
#include "xenia/kernel/xevent.h"
#include "xenia/kernel/xthread.h"

DEFINE_string(kinect, "idle",
              "Kinect sensor reported to games: idle (one player standing "
              "still), empty (sensor ready, nobody in view), off (no Kinect) "
              "or real (Kinect 360 on USB).",
              "Kinect");
DEFINE_path(kinect_dump_image, "",
            "Debug: write the loaded title image to this file (never share "
            "it: it is game content).",
            "Kinect");

namespace xe {
namespace kernel {
namespace kinect {

namespace {

constexpr uint32_t kSOk = 0;
constexpr uint32_t kEInvalidArg = 0x80070057;
constexpr uint32_t kFrameNoData = 0x83010001;  // E_NUI_FRAME_NO_DATA
constexpr uint32_t kFrameBytes = 2736;
constexpr uint32_t kHeaderBytes = 48;
constexpr uint32_t kSkeletonBytes = 448;
constexpr uint32_t kJoints = 20;
constexpr uint32_t kTracked = 2;
constexpr uint32_t kInferred = 1;
constexpr uint32_t kUserIndexNone = 0xFE;
constexpr uint32_t kStreamTag = 0x4E550000;  // "NU" + stream type
constexpr float kSensorHeight = 0.9f;        // floor 0.9 m below the sensor

Mode ParseMode() {
  const std::string& name = cvars::kinect;
  if (name == "off") return Mode::kOff;
  if (name == "empty") return Mode::kEmpty;
  if (name == "real") return Mode::kReal;
  if (name != "idle") {
    XELOGW("Kinect: unknown mode '{}' (idle, empty, off, real); using idle",
           name);
  }
  return Mode::kIdle;
}

struct State {
  Mode mode = Mode::kIdle;
  KernelState* kernel_state = nullptr;
  std::atomic<uint32_t> frame_event{0};
  std::atomic<uint32_t> frame_number{0};
  std::atomic<bool> clock_started{false};
  std::chrono::steady_clock::time_point start =
      std::chrono::steady_clock::now();
  std::unique_ptr<SkeletonSource> source;
  std::mutex source_mutex;
};

State& state() {
  static State s;
  return s;
}

bool PlayerModes() {
  return state().mode == Mode::kIdle || state().mode == Mode::kReal;
}

uint8_t* Guest(uint32_t address) {
  return state().kernel_state->memory()->TranslateVirtual(address);
}

void Write32(uint32_t address, uint32_t value) {
  xe::store_and_swap<uint32_t>(Guest(address), value);
}

void WriteFloat(uint32_t address, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  Write32(address, bits);
}

void WriteVector(uint32_t address, float x, float y, float z, float w) {
  WriteFloat(address + 0, x);
  WriteFloat(address + 4, y);
  WriteFloat(address + 8, z);
  WriteFloat(address + 12, w);
}

void WriteSkeleton(uint32_t skel, const Skeleton& s) {
  Write32(skel + 0, kTracked);
  Write32(skel + 4, s.tracking_id);
  Write32(skel + 8, 0xFFFFFFFF);  // not enrolled
  Write32(skel + 12, kUserIndexNone);
  const Joint& hip = s.joints[0];
  WriteVector(skel + 16, hip.x, hip.y, hip.z, 1.0f);
  for (uint32_t j = 0; j < kJoints; j++) {
    const Joint& p = s.joints[j];
    WriteVector(skel + 32 + j * 16, p.x, p.y, p.z, 1.0f);
    Write32(skel + 352 + j * 4, s.joint_tracked[j] ? kTracked : kInferred);
  }
  Write32(skel + 432, 0);  // quality: nothing clipped
}

void FillFrame(uint32_t frame) {
  auto& st = state();
  std::memset(Guest(frame), 0, kFrameBytes);
  const uint64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - st.start)
                          .count();
  Write32(frame + 0, uint32_t(ms >> 32));
  Write32(frame + 4, uint32_t(ms));
  Write32(frame + 8, st.frame_number++);
  Write32(frame + 12, 0);
  WriteVector(frame + 16, 0.0f, 1.0f, 0.0f, kSensorHeight);
  WriteVector(frame + 32, 0.0f, 1.0f, 0.0f, 0.0f);
  if (!PlayerModes()) return;
  std::vector<Skeleton> skeletons;
  {
    std::lock_guard<std::mutex> lock(st.source_mutex);
    if (st.source) skeletons = st.source->Latest();
  }
  for (size_t i = 0; i < skeletons.size() && i < 6; i++) {
    WriteSkeleton(frame + kHeaderBytes + uint32_t(i) * kSkeletonBytes,
                  skeletons[i]);
  }
}

// The sensor's "frame end" event, at the Kinect's 30 frames per second.
void FrameClock() {
  auto next = std::chrono::steady_clock::now();
  for (;;) {
    next += std::chrono::microseconds(33333);
    std::this_thread::sleep_until(next);
    const uint32_t handle = state().frame_event.load();
    if (!handle) continue;
    auto ev = state().kernel_state->object_table()->LookupObject<XEvent>(
        handle);
    if (ev) ev->Set(0, false);
  }
}

void StartSource() {
  auto& st = state();
  std::lock_guard<std::mutex> lock(st.source_mutex);
  if (st.source) return;
  st.source = st.mode == Mode::kReal ? CreateRealSource() : nullptr;
  if (!st.source) st.source = CreateStandingSource();
  if (st.mode == Mode::kReal && !st.source->is_real()) {
    XELOGW("Kinect: the real sensor is not available; using a standing player");
  }
}

// --- Replaced NUI entry points ----------------------------------------------
// Arguments arrive in r3..r10; the result goes back in r3.

void NuiInitialize(cpu::ppc::PPCContext* ctx, KernelState*) {
  XELOGI("Kinect: NuiInitialize(flags {:08X}): emulated sensor, mode {}",
         uint32_t(ctx->r[3]), cvars::kinect);
  if (PlayerModes()) StartSource();
  if (!state().clock_started.exchange(true)) std::thread(FrameClock).detach();
  ctx->r[3] = kSOk;
}

void NuiShutdown(cpu::ppc::PPCContext* ctx, KernelState*) {
  state().frame_event = 0;
  ctx->r[3] = kSOk;
}

void NuiSetFrameEndEvent(cpu::ppc::PPCContext* ctx, KernelState*) {
  state().frame_event = uint32_t(ctx->r[3]);
  ctx->r[3] = kSOk;
}

void NuiSkeletonTrackingEnable(cpu::ppc::PPCContext* ctx, KernelState*) {
  ctx->r[3] = kSOk;
}

void NuiImageStreamOpen(cpu::ppc::PPCContext* ctx, KernelState*) {
  const uint32_t stream_out = uint32_t(ctx->r[8]);
  XELOGI(
      "Kinect: NuiImageStreamOpen(type {}, resolution {}, flags {:08X}, "
      "frame limit {}, event {:08X}) from {:08X}",
      uint32_t(ctx->r[3]), uint32_t(ctx->r[4]), uint32_t(ctx->r[5]),
      uint32_t(ctx->r[6]), uint32_t(ctx->r[7]), uint32_t(ctx->lr));
  if (stream_out) Write32(stream_out, kStreamTag | (uint32_t(ctx->r[3]) & 0xFF));
  ctx->r[3] = kSOk;
}

void NuiImageStreamGetNextFrame(cpu::ppc::PPCContext* ctx, KernelState*) {
  const uint32_t stream = uint32_t(ctx->r[3]);
  const uint32_t frame_out = uint32_t(ctx->r[5]);
  // Log the first request of each stream, and then every 1000th.
  static std::atomic<uint32_t> calls[256];
  const uint32_t n = calls[stream & 0xFF]++;
  if (n == 0 || n % 1000 == 999) {
    XELOGI("Kinect: NuiImageStreamGetNextFrame(stream {:08X}, timeout {}) "
           "call {} from {:08X}",
           stream, uint32_t(ctx->r[4]), n + 1, uint32_t(ctx->lr));
  }
  if (frame_out) Write32(frame_out, 0);
  ctx->r[3] = kFrameNoData;  // no camera images yet
}

void NuiImageStreamReleaseFrame(cpu::ppc::PPCContext* ctx, KernelState*) {
  ctx->r[3] = kSOk;
}

void NuiSkeletonGetNextFrame(cpu::ppc::PPCContext* ctx, KernelState*) {
  const uint32_t frame = uint32_t(ctx->r[4]);
  if (!frame) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  FillFrame(frame);
  ctx->r[3] = kSOk;
}

// Biometric sign-in: a tracked player is identified as enrollment 0, the
// profile signed in on user 0. The result is passed to the game's callback:
// +0 1 (finished), +16 0 (no error), +20 enrollment index, +24 0 (no more).
void NuiIdentityIdentify(cpu::ppc::PPCContext* ctx, KernelState* ks) {
  const uint32_t callback = uint32_t(ctx->r[5]);
  const uint32_t context = uint32_t(ctx->r[6]);
  if (!PlayerModes() || !callback) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  XELOGI("Kinect: tracking id {} identified as enrollment 0 (user 0)",
         uint32_t(ctx->r[3]));
  const uint32_t result = ks->memory()->SystemHeapAlloc(32);
  std::memset(Guest(result), 0, 32);
  Write32(result + 0, 1);
  uint64_t args[] = {context, result};
  ks->processor()->Execute(XThread::GetCurrentThread()->thread_state(),
                           callback, args, xe::countof(args));
  ks->memory()->SystemHeapFree(result);
  ctx->r[3] = kSOk;
}

void NuiIdentityGetEnrollmentInformation(cpu::ppc::PPCContext* ctx,
                                         KernelState*) {
  const uint32_t index = uint32_t(ctx->r[3]);
  const uint32_t info = uint32_t(ctx->r[4]);
  if (index >= 8) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  if (info) {
    const bool enrolled = PlayerModes() && index == 0;
    Write32(info + 0, enrolled ? 0 : kUserIndexNone);
    Write32(info + 4, enrolled ? 1 : 0);
  }
  ctx->r[3] = kSOk;
}

cpu::GuestFunction::ExternHandler HandlerFor(NuiFunction function) {
  switch (function) {
    case NuiFunction::kInitialize:
      return NuiInitialize;
    case NuiFunction::kShutdown:
      return NuiShutdown;
    case NuiFunction::kSetFrameEndEvent:
      return NuiSetFrameEndEvent;
    case NuiFunction::kSkeletonTrackingEnable:
      return NuiSkeletonTrackingEnable;
    case NuiFunction::kImageStreamOpen:
      return NuiImageStreamOpen;
    case NuiFunction::kImageStreamGetNextFrame:
      return NuiImageStreamGetNextFrame;
    case NuiFunction::kImageStreamReleaseFrame:
      return NuiImageStreamReleaseFrame;
    case NuiFunction::kSkeletonGetNextFrame:
      return NuiSkeletonGetNextFrame;
    case NuiFunction::kIdentityIdentify:
      return NuiIdentityIdentify;
    case NuiFunction::kIdentityGetEnrollmentInformation:
      return NuiIdentityGetEnrollmentInformation;
    default:
      return nullptr;
  }
}

// Turns the guest function at `address` into a call to `handler`, the same
// way Xenia binds kernel imports: "sc 2; blr" makes the translated function
// call its extern handler.
bool Replace(cpu::XexModule* xex, uint32_t address, const char* name,
             cpu::GuestFunction::ExternHandler handler) {
  // The image is write-protected once loaded: lift the protection around the
  // write, as the title patcher does.
  Memory* memory = state().kernel_state->memory();
  BaseHeap* heap = memory->LookupHeap(address);
  if (!heap) return false;
  uint32_t old_protect = 0;
  heap->QueryProtect(address, &old_protect);
  heap->Protect(address, 8, kMemoryProtectRead | kMemoryProtectWrite);
  uint8_t* p = Guest(address);
  xe::store_and_swap<uint32_t>(p + 0, 0x44000042);  // sc 2
  xe::store_and_swap<uint32_t>(p + 4, 0x4E800020);  // blr
  heap->Protect(address, 8, old_protect);
  cpu::Function* function = nullptr;
  xex->DeclareFunction(address, &function);
  if (!function || !function->is_guest()) return false;
  function->set_end_address(address + 4);
  function->set_name(name);
  static_cast<cpu::GuestFunction*>(function)->SetupExtern(handler);
  function->set_status(cpu::Symbol::Status::kDeclared);
  return true;
}

}  // namespace

Mode GetMode() { return state().mode; }

void Shutdown() {
  auto& st = state();
  st.frame_event = 0;
  std::unique_ptr<SkeletonSource> source;
  {
    std::lock_guard<std::mutex> lock(st.source_mutex);
    source = std::move(st.source);
  }
  source.reset();
}

uint32_t DeviceStatusBits() {
  return state().mode == Mode::kOff ? 0 : 0x3;
}

void OnModuleLoaded(KernelState* kernel_state, UserModule* module) {
  auto& st = state();
  st.kernel_state = kernel_state;
  st.mode = ParseMode();
  cpu::XexModule* xex = module->xex_module();
  if (!xex || !module->is_executable()) return;

  const uint32_t base = xex->base_address();
  const uint32_t size = xex->image_size();
  const uint8_t* image = Guest(base);

  if (!cvars::kinect_dump_image.empty()) {
    if (FILE* f = xe::filesystem::OpenFile(cvars::kinect_dump_image, "wb")) {
      fwrite(image, 1, size, f);
      fclose(f);
      XELOGI("Kinect: wrote the title image ({} bytes at {:08X}) to {}", size,
             base, xe::path_to_utf8(cvars::kinect_dump_image));
    }
  }

  const std::vector<NuiMatch> matches = FindNuiFunctions(image, base, size);
  XELOGI("Kinect: title {:08X}, NUI library: {} of {} entry points found",
         module->title_id(), matches.size(), size_t(NuiFunction::kCount));
  for (const NuiMatch& m : matches) {
    XELOGI("Kinect:   {:08X} {}", m.address, NuiFunctionName(m.function));
  }
  if (st.mode == Mode::kOff || matches.empty()) return;

  for (const NuiMatch& m : matches) {
    auto handler = HandlerFor(m.function);
    if (!handler) continue;
    if (!Replace(xex, m.address, NuiFunctionName(m.function), handler)) {
      XELOGE("Kinect: could not replace {} at {:08X}",
             NuiFunctionName(m.function), m.address);
    }
  }
}

}  // namespace kinect
}  // namespace kernel
}  // namespace xe
