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
//   NuiImageStreamGetNextFrame(stream, timeout, **frame)        -> a frame per camera frame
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
#include "xenia/memory.h"

DEFINE_string(kinect, "auto",
              "Kinect sensor reported to games: auto (the Kinect 360 if one "
              "is connected, otherwise the emulated player), real (Kinect 360 "
              "on USB), idle (emulated player standing still), empty (sensor "
              "ready, nobody in view) or off (no Kinect).",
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
  // auto: the real sensor, falling back to the emulated player when no
  // Kinect 360 can be opened (StartSource does the fallback).
  if (name == "real" || name == "auto") return Mode::kReal;
  if (name != "idle") {
    XELOGW(
        "Kinect: unknown mode '{}' (auto, real, idle, empty, off); using auto",
        name);
    return Mode::kReal;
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
    XELOGW(
        "Kinect: no Kinect 360 could be opened; the game gets the emulated "
        "player standing still");
  } else if (st.source->is_real()) {
    XELOGI("Kinect: the game gets the Kinect 360 camera");
  }
}

// --- Replaced NUI entry points ----------------------------------------------
// Arguments arrive in r3..r10; the result goes back in r3.

void NuiInitialize(cpu::ppc::PPCContext* ctx, KernelState*) {
  XELOGI("Kinect: NuiInitialize(flags {:08X}): emulated sensor, mode {}",
         uint32_t(ctx->r[3]), cvars::kinect);
  if (state().mode != Mode::kOff) StartSource();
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

// --- Image streams -----------------------------------------------------------
//
// The NUI library of the title (observed in Just Dance 2015) hands out a
// NUI_IMAGE_FRAME per frame whose pFrameTexture is an Xbox 360 D3D texture
// header over linear memory. Titles lock it (the game's own D3D LockRect
// reads the GPU fetch constant: base address, pitch, size) and copy
// height * pitch bytes. Pixel formats, from the library's per-type table:
// depth images are 16-bit big-endian (depth in mm << 3 | player index), color
// is 32-bit X8R8G8B8, big-endian.

enum class ImageKind { kDepthAndPlayer, kDepth, kColor };

struct ImageStream {
  uint32_t type = 0;
  uint32_t resolution = 0;
  ImageKind kind = ImageKind::kDepth;
  uint32_t width = 0, height = 0, bytes_per_pixel = 0, pitch = 0;
  uint32_t frame = 0;   // NUI_IMAGE_FRAME (0x28) + texture header (0x34)
  uint32_t pixels = 0;  // physical memory
  uint64_t last_sequence = 0;
  uint32_t frame_number = 0;
  uint32_t delivered = 0;
};

constexpr uint32_t kImageFrameBytes = 0x28;
constexpr uint32_t kTextureHeaderBytes = 0x34;
constexpr uint32_t kMaxStreams = 16;
constexpr uint32_t kFrameNotReady = 0x83010001;

std::mutex& StreamMutex() {
  static std::mutex m;
  return m;
}
std::vector<ImageStream>& Streams() {
  static std::vector<ImageStream> s;
  return s;
}

// NUI_IMAGE_TYPE of the console library (names in its type table).
bool ImageKindOf(uint32_t type, ImageKind& kind) {
  switch (type) {
    case 0:  // DEPTH_AND_PLAYER_INDEX
    case 4:  // DEPTH_AND_PLAYER_INDEX_IN_COLOR_SPACE
    case 7:  // DEPTH_AND_PLAYER_INDEX_80x60
      kind = ImageKind::kDepthAndPlayer;
      return true;
    case 3:  // DEPTH
    case 5:  // DEPTH_IN_COLOR_SPACE
    case 8:  // DEPTH_80x60
      kind = ImageKind::kDepth;
      return true;
    case 1:  // COLOR
      kind = ImageKind::kColor;
      return true;
    default:  // 2 COLOR_YUV, 6 COLOR_IN_DEPTH_SPACE: not provided
      return false;
  }
}

// The base address is the CPU (virtual) address, as XGOffsetResourceAddress
// leaves it: the title's LockRect returns it unchanged.
void WriteTextureHeader(uint32_t header, const ImageStream& s) {
  // D3DResource: Common (texture, CPU cached), ReferenceCount, Fence,
  // ReadFence, Identifier, BaseFlush; D3DBaseTexture: MipFlush.
  Write32(header + 0x00, 0x00200003);
  Write32(header + 0x04, 1);
  Write32(header + 0x08, 0);
  Write32(header + 0x0C, 0);
  Write32(header + 0x10, 0);
  Write32(header + 0x14, 0xFFFF0000);
  Write32(header + 0x18, 0xFFFF0000);
  // GPU texture fetch constant, 6 dwords.
  const uint32_t format =
      s.kind == ImageKind::kColor ? 0x86   // k_8_8_8_8, endian 8in32
                                  : 0x58;  // k_16, endian 8in16
  Write32(header + 0x1C, 2 | ((s.pitch / s.bytes_per_pixel / 32) << 22));
  Write32(header + 0x20, format | (s.pixels & 0xFFFFF000));
  Write32(header + 0x24, (s.width - 1) | ((s.height - 1) << 13));
  Write32(header + 0x28, 0x688 << 1);  // swizzle XYZW
  Write32(header + 0x2C, 0);
  Write32(header + 0x30, 1 << 9);  // 2D, no mips
}

// Converts the 640x480 camera images to the stream's size and format.
void FillPixels(const ImageStream& s, const SensorImages& images) {
  uint8_t* out = Guest(s.pixels);
  const bool have_depth = images.depth.size() >= kImageWidth * kImageHeight;
  const bool have_rgb = images.rgb.size() >= kImageWidth * kImageHeight * 3;
  for (uint32_t y = 0; y < s.height; y++) {
    const uint32_t sy = y * kImageHeight / s.height;
    uint8_t* row = out + y * s.pitch;
    for (uint32_t x = 0; x < s.width; x++) {
      const uint32_t i = sy * kImageWidth + x * kImageWidth / s.width;
      if (s.kind == ImageKind::kColor) {
        uint32_t argb = 0xFF000000;
        if (have_rgb) {
          const uint8_t* p = &images.rgb[i * 3];
          argb |= (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2];
        }
        xe::store_and_swap<uint32_t>(row + x * 4, argb);
      } else {
        uint16_t value = 0;
        if (have_depth) {
          value = uint16_t(std::min<uint32_t>(images.depth[i], 0x1FFF) << 3);
          if (s.kind == ImageKind::kDepthAndPlayer && !images.player.empty()) {
            value |= images.player[i] & 7;
          }
        }
        xe::store_and_swap<uint16_t>(row + x * 2, value);
      }
    }
  }
}

void NuiImageStreamOpen(cpu::ppc::PPCContext* ctx, KernelState*) {
  const uint32_t type = uint32_t(ctx->r[3]);
  const uint32_t resolution = uint32_t(ctx->r[4]);
  const uint32_t stream_out = uint32_t(ctx->r[8]);
  XELOGI(
      "Kinect: NuiImageStreamOpen(type {}, resolution {}, flags {:08X}, "
      "frame limit {}, event {:08X}) from {:08X}",
      type, resolution, uint32_t(ctx->r[5]), uint32_t(ctx->r[6]),
      uint32_t(ctx->r[7]), uint32_t(ctx->lr));
  ImageKind kind;
  if (!stream_out || resolution > 2 || !ImageKindOf(type, kind)) {
    XELOGW("Kinect: image type {} resolution {} is not provided", type,
           resolution);
    ctx->r[3] = kEInvalidArg;
    return;
  }
  std::lock_guard<std::mutex> lock(StreamMutex());
  auto& streams = Streams();
  // Opening the same stream again (after NuiShutdown) reuses its memory.
  for (uint32_t i = 0; i < streams.size(); i++) {
    if (streams[i].type == type && streams[i].resolution == resolution) {
      Write32(stream_out, kStreamTag | i);
      ctx->r[3] = kSOk;
      return;
    }
  }
  if (streams.size() >= kMaxStreams) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  ImageStream s;
  s.type = type;
  s.resolution = resolution;
  s.kind = kind;
  constexpr uint32_t kSizes[3][2] = {{80, 60}, {320, 240}, {640, 480}};
  s.width = kSizes[resolution][0];
  s.height = kSizes[resolution][1];
  s.bytes_per_pixel = kind == ImageKind::kColor ? 4 : 2;
  // Rows padded to 256 bytes, as the console library sizes its frames (320x240
  // depth: 768-byte rows; 80x60: 256-byte rows).
  s.pitch = (s.width * s.bytes_per_pixel + 255) & ~255u;
  Memory* memory = state().kernel_state->memory();
  s.frame = memory->SystemHeapAlloc(kImageFrameBytes + kTextureHeaderBytes);
  s.pixels = memory->SystemHeapAlloc((s.pitch * s.height + 0xFFF) & ~0xFFFu,
                                     0x1000, kSystemHeapPhysical);
  if (!s.frame || !s.pixels) {
    XELOGE("Kinect: out of guest memory for an image stream");
    ctx->r[3] = 0x8007000E;  // E_OUTOFMEMORY
    return;
  }
  WriteTextureHeader(s.frame + kImageFrameBytes, s);
  XELOGI("Kinect: image stream {} = type {} {}x{}, frame {:08X}, pixels {:08X}",
         streams.size(), type, s.width, s.height, s.frame, s.pixels);
  Write32(stream_out, kStreamTag | uint32_t(streams.size()));
  streams.push_back(s);
  ctx->r[3] = kSOk;
}

void NuiImageStreamGetNextFrame(cpu::ppc::PPCContext* ctx, KernelState*) {
  const uint32_t handle = uint32_t(ctx->r[3]);
  const uint32_t frame_out = uint32_t(ctx->r[5]);
  if (!frame_out) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  Write32(frame_out, 0);
  std::shared_ptr<const SensorImages> images;
  if (PlayerModes() || state().mode == Mode::kEmpty) {
    std::lock_guard<std::mutex> lock(state().source_mutex);
    if (state().source) images = state().source->LatestImages();
  }
  std::lock_guard<std::mutex> lock(StreamMutex());
  auto& streams = Streams();
  const uint32_t index = handle - kStreamTag;
  if ((handle & 0xFFFF0000) != kStreamTag || index >= streams.size()) {
    ctx->r[3] = kEInvalidArg;
    return;
  }
  ImageStream& s = streams[index];
  // A frame only when the camera has a new one, as on the console.
  if (!images || images->sequence == s.last_sequence) {
    ctx->r[3] = kFrameNotReady;
    return;
  }
  s.last_sequence = images->sequence;
  if (state().mode == Mode::kEmpty) {
    // Nobody in view: the images without the player.
    SensorImages empty = *images;
    std::fill(empty.player.begin(), empty.player.end(), 0);
    FillPixels(s, empty);
  } else {
    FillPixels(s, *images);
  }
  const uint64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - state().start)
                          .count();
  const uint32_t f = s.frame;
  Write32(f + 0x00, uint32_t(ms >> 32));  // liTimeStamp
  Write32(f + 0x04, uint32_t(ms));
  Write32(f + 0x08, s.frame_number++);   // dwFrameNumber
  Write32(f + 0x0C, s.type);             // eImageType
  Write32(f + 0x10, s.resolution);       // eResolution
  Write32(f + 0x14, f + kImageFrameBytes);  // pFrameTexture
  Write32(f + 0x18, 0);                  // dwFrameFlags
  Write32(f + 0x1C, 0);                  // ViewArea: digital zoom 1x
  Write32(f + 0x20, 0);                  //   centre x
  Write32(f + 0x24, 0);                  //   centre y
  Write32(frame_out, f);
  if (s.delivered++ == 0) {
    XELOGI("Kinect: first frame of image stream {} (type {}) delivered", index,
           s.type);
  }
  ctx->r[3] = kSOk;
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

void SetModeSetting(const std::string& name) {
  OVERRIDE_string(kinect, name);
}

void Shutdown() {
  auto& st = state();
  st.frame_event = 0;
  std::unique_ptr<SkeletonSource> source;
  {
    std::lock_guard<std::mutex> lock(st.source_mutex);
    source = std::move(st.source);
  }
  if (source) {
    source.reset();
    XELOGI("Kinect: sensor stopped (standby until a title starts it)");
  }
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

  // A new title (also one launched after another in the same session): the
  // previous title's guest memory, events and streams are gone.
  st.frame_event = 0;
  st.frame_number = 0;
  {
    std::lock_guard<std::mutex> lock(StreamMutex());
    if (!Streams().empty()) {
      XELOGI("Kinect: forgetting {} image streams of the previous title",
             Streams().size());
    }
    Streams().clear();
  }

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
