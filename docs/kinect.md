# Kinect in XWK

## Options

Options are Xenia-style cvars: pass them on the command line (`--name=value`) or set them in
the `[Kinect]` section of the configuration file.

| Option | Values | Meaning |
|---|---|---|
| `kinect` | `auto` (default), `real`, `idle`, `empty`, `off` | `auto`: the Kinect 360 if one is connected, otherwise the emulated player. `real`: a Kinect 360 on USB (same fallback when none can be opened). `idle`: one player standing still in front of the sensor, so Kinect-only screens can be passed with a controller. `empty`: sensor ready, nobody in view. `off`: no Kinect (the game's own NUI code runs). |
| `kinect_check` | `false` (default), `true` | Open **Kinect > Check Kinect** when XWK starts. |
| `kinect_mirror` | `true` (default), `false` | Mirrors the Kinect 360 camera images (color, depth, silhouettes) left to right, as the games expect. |
| `kinect_motion` | empty, `wave` | Debug: `wave` makes the emulated player swing both arms once per second (useful to check that a game scores from the skeleton). |
| `kinect_dump_image` | file path | Debug: writes the loaded game image to a file. It is game content: never share it. |

Example:

```powershell
.\build\bin\Windows\Release\xenia_canary.exe --kinect=auto "path\to\game.iso"
```

## Checking the sensor and framing the play area

**Kinect > Check Kinect** (only while no game runs) turns the sensor on and shows:

- **Camera and skeleton**: the color image with the tracked skeleton drawn over it (green
  bones are tracked, yellow ones inferred);
- **Silhouettes**: the players as the games draw them, over a dim depth image of the room;
- framing hints: whether someone is tracked, the distance (1.5 to 3.5 m works), whether the
  head and feet are in view, and whether the player is centred.

The window starts on the source of the `kinect` option (the camera with `kinect=auto` or
`kinect=real`, the emulated player otherwise) and can switch between them. The choice is
also what the games get: it sets `kinect` to `auto` (Kinect 360) or `idle` (emulated player)
and saves the configuration. The sensor is turned off when the
window closes or a game starts. If a game is running, the menu asks to stop it first.

The Kinect also goes to standby when the emulation stops (**File > Stop Game**), not only
when XWK closes; the next game turns it on again.

## Real Kinect 360 (`--kinect=real`)

The real sensor needs optional local dependencies in `deps/kinect`. When they are missing,
XWK still builds and `--kinect=real` falls back to the emulated standing player.

```
deps/kinect/
  libfreenect/include/libfreenect/*.h, libfreenect/lib/freenect.lib, freenect.dll
  libusb/libusb-1.0.dll
  onnxruntime/include/*.h, onnxruntime/lib/onnxruntime.lib, onnxruntime.dll
  models/rtmpose-m-halpe26-256x192.onnx
```

- **libfreenect**: build it from source with Visual Studio (static C library off, shared on).
- **libusb**: the official Windows binaries (`VS2022/MS64/dll`).
- **ONNX Runtime**: the official CPU release for Windows x64.
- **Pose model**: RTMPose-m Halpe26 256x192 exported to ONNX (from OpenMMLab).

The Kinect camera must use the Windows **WinUSB** driver (Device Manager, "Kinect for
Windows Camera" or "Xbox NUI Camera"). Do not install the Kinect for Windows SDK camera
driver: Memory Integrity (HVCI) blocks it.

On each color frame, the tracker finds the person from the depth image, runs the pose model,
lifts the 26 key points to 3D with the registered depth and maps them to the 20 Kinect
joints. Only one player is tracked for now. The camera is turned off when the emulator
closes.

## How it works

Kinect games link Microsoft's NUI library into their executable. When a game loads, XWK
scans its image for the NUI entry points (`src/xenia/kernel/kinect/nui_signatures.cc`). Each
signature is a hash of the first 16 instructions of a function with branch displacements and
16-bit immediates masked out, so the same library is recognized wherever it is linked. Only
hashes are stored in the source, never game code.

The matched functions are replaced with host code (`nui_hle.cc`) in the same way Xenia binds
kernel imports. The skeleton frames come from a `SkeletonSource`
(`skeleton_source.cc`): the emulated standing player or, with `kinect=real`, the real sensor.

### Camera images

Games also read image streams: the player silhouettes in the menus, at step-in and during
songs come from the depth image with the player index, and the photos of the players come
from the color image. XWK fills these streams from the same source:

| Stream (`NUI_IMAGE_TYPE`) | Sizes | XWK pixels |
|---|---|---|
| 0 `DEPTH_AND_PLAYER_INDEX`, 4 `..._IN_COLOR_SPACE`, 7 `..._80x60` | 320x240, 80x60 | 16-bit big-endian, depth in mm `<< 3` \| player (1 = first skeleton) |
| 3 `DEPTH`, 5 `DEPTH_IN_COLOR_SPACE`, 8 `DEPTH_80x60` | 320x240, 80x60 | same, player 0 |
| 1 `COLOR` | 640x480 | 32-bit X8R8G8B8, big-endian |

Types 2 (`COLOR_YUV`) and 6 (`COLOR_IN_DEPTH_SPACE`) are not provided yet. Each frame is a
`NUI_IMAGE_FRAME` whose texture is an Xbox 360 D3D texture header over linear memory, with
rows padded to 256 bytes, as the console library builds them. With `kinect=idle` the images
show the emulated player drawn from its skeleton; with `kinect=real` they are the camera's,
with the player marked from the depth around the tracked skeleton.

The log lists what was found, for example:

```
Kinect: title 555308C1, NUI library: 10 of 10 entry points found
```

If a game shows fewer entry points, its NUI library is a variant not covered yet: a new
signature has to be added for it.
