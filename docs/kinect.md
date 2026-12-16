# Kinect in XWK

## Options

Options are Xenia-style cvars: pass them on the command line (`--name=value`) or set them in
the `[Kinect]` section of the configuration file.

| Option | Values | Meaning |
|---|---|---|
| `kinect` | `idle` (default), `empty`, `off`, `real` | `idle`: one player standing still in front of the sensor, so Kinect-only screens can be passed with a controller. `empty`: sensor ready, nobody in view. `off`: no Kinect (the game's own NUI code runs). `real`: a Kinect 360 on USB. |
| `kinect_motion` | empty, `wave` | Debug: `wave` makes the emulated player swing both arms once per second (useful to check that a game scores from the skeleton). |
| `kinect_dump_image` | file path | Debug: writes the loaded game image to a file. It is game content: never share it. |

Example:

```powershell
.\build\bin\Windows\Release\xenia_canary.exe --kinect=idle "path\to\game.iso"
```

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

The log lists what was found, for example:

```
Kinect: title 555308C1, NUI library: 10 of 10 entry points found
```

If a game shows fewer entry points, its NUI library is a variant not covered yet: a new
signature has to be added for it.
