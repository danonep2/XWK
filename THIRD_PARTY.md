# Third-party components

XWK is based on [Xenia Canary](https://github.com/xenia-canary/xenia-canary)
(Copyright (c) 2015, Ben Vanik), distributed under the BSD 3-Clause license in
[LICENSE](LICENSE). Inherited source files keep their original copyright headers.

## Inherited from Xenia Canary (`third_party/`, git submodules)

Each submodule carries its own license file. Summary as checked on 2026-12-15:

| Component | License |
|---|---|
| xbyak, capstone, rapidcsv, snappy, xxHash, zstd (BSD option) | BSD |
| imgui, fmt, tomlplusplus, cxxopts, pugixml, discord-rpc, disruptorplus, aes_128, FidelityFX CAS/FSR, VulkanMemoryAllocator, DirectX-Headers, rapidjson, date | MIT |
| ZArchive | MIT-0 |
| SDL3, zlib-ng | zlib |
| Catch2, utfcpp | Boost Software License 1.0 |
| SPIRV-Tools, xbyak_aarch64 | Apache 2.0 |
| Vulkan-Headers, glslang | Apache 2.0 / MIT / BSD (per file) |
| DirectXShaderCompiler | University of Illinois/NCSA (LLVM) |
| **FFmpeg** (configured as "LGPL version 2.1 or later", no GPL parts) | **LGPL 2.1+** |
| **libusb** | **LGPL 2.1** |

FFmpeg and libusb are LGPL. They are built from the source in `third_party/` and that source
(including Xenia's FFmpeg configuration in `third_party/ffmpeg-xenia`) is part of this
repository, so anyone can rebuild XWK with a modified version of them.

## Added by XWK

Optional, for `--kinect=real`. They are **not** in the repository: each user places them in
`deps/kinect` (see [docs/kinect.md](docs/kinect.md)). XWK links them dynamically
(delay-loaded DLLs).

| Component | License | Use |
|---|---|---|
| [libfreenect](https://github.com/OpenKinect/libfreenect) | Apache 2.0 (or GPL 2.0; XWK uses it under Apache 2.0) | Kinect 360 camera over USB |
| [libusb](https://libusb.info/) (DLL used by libfreenect) | LGPL 2.1 | USB access for libfreenect |
| [ONNX Runtime](https://github.com/microsoft/onnxruntime) | MIT | Runs the pose model on the CPU |
| [RTMPose-m Halpe26](https://github.com/open-mmlab/mmpose) model weights | Apache 2.0 (some training datasets have research-only terms) | Body pose from the color image |
