#!/usr/bin/env python3
"""Writes the license texts of the third-party parts inside xwk.exe.

Usage: collect.py <output.txt>

The releases carry this file next to the executable: most of these licenses ask
for their text and copyright notice with binary copies. THIRD_PARTY.md has the
summary. A component added to the Windows build must be added here too.
"""

import os
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
REPOSITORY = "https://github.com/danonep2/XWK"

# Component -> files with its license.
FILES = {
    "aes_128": ["third_party/aes_128/LICENSE"],
    "capstone": [
        "third_party/capstone/LICENSES/LICENSE.TXT",
        "third_party/capstone/LICENSES/LICENSE_LLVM.TXT",
    ],
    "cxxopts": ["third_party/cxxopts/LICENSE"],
    "date": ["third_party/date/LICENSE.txt"],
    "DES (Faraz Fallahi)": ["third_party/crypto/des/LICENSE"],
    "DirectX-Headers": ["third_party/DirectX-Headers/LICENSE"],
    "DirectXShaderCompiler": ["third_party/DirectXShaderCompiler/LICENSE.TXT"],
    "discord-rpc": ["third_party/discord-rpc/LICENSE"],
    "disruptorplus": ["third_party/disruptorplus/LICENSE.txt"],
    "FFmpeg (LGPL 2.1 or later)": [
        "third_party/FFmpeg/LICENSE.md",
        "third_party/FFmpeg/COPYING.LGPLv2.1",
    ],
    "FidelityFX CAS": ["third_party/FidelityFX-CAS/LICENSE.txt"],
    "FidelityFX FSR": ["third_party/FidelityFX-FSR/license.txt"],
    "fmt": ["third_party/fmt/LICENSE"],
    "FXAA": ["third_party/fxaa/LICENSE"],
    "glslang": ["third_party/glslang/LICENSE.txt"],
    "half": ["third_party/half/LICENSE.txt"],
    "imgui": ["third_party/imgui/LICENSE.txt"],
    "libmspack (LGPL 2.1)": ["third_party/mspack/COPYING.LIB"],
    "libusb (LGPL 2.1 or later)": ["third_party/libusb/COPYING"],
    "LLVM (support headers)": ["third_party/llvm/LICENSE.txt"],
    "M PLUS 1p (font)": ["assets/font/OFL.txt"],
    "pugixml": ["third_party/pugixml/LICENSE.md"],
    "rapidcsv": ["third_party/rapidcsv/LICENSE"],
    "rapidjson": ["third_party/rapidjson/license.txt"],
    "SDL3": ["third_party/SDL3/LICENSE.txt"],
    "snappy": ["third_party/snappy/COPYING"],
    "SPIRV-Tools": ["third_party/SPIRV-Tools/LICENSE"],
    "tabulate": [
        "third_party/tabulate/LICENSE",
        "third_party/tabulate/LICENSE.optional-lite",
        "third_party/tabulate/LICENSE.termcolor",
        "third_party/tabulate/LICENSE.variant-lite",
    ],
    "tomlplusplus": ["third_party/tomlplusplus/LICENSE"],
    "utfcpp": ["third_party/utfcpp/LICENSE"],
    "Vulkan-Headers": [
        "third_party/Vulkan-Headers/LICENSE.md",
        "third_party/Vulkan-Headers/LICENSES/Apache-2.0.txt",
        "third_party/Vulkan-Headers/LICENSES/MIT.txt",
    ],
    "VulkanMemoryAllocator": ["third_party/VulkanMemoryAllocator/LICENSE.txt"],
    "xbyak": ["third_party/xbyak/COPYRIGHT"],
    "xxHash": ["third_party/xxhash/LICENSE"],
    "ZArchive": ["third_party/zarchive/LICENSE"],
    "zlib-ng": ["third_party/zlib-ng/LICENSE.md"],
    "zstd": ["third_party/zstd/LICENSE"],
}

# Component -> (source file, first text, last text) when the license is only in
# the source. The whole lines from the first to the last text are taken.
EXCERPTS = {
    "DXBC checksum (AMD, derived from the RSA Data Security, Inc. MD5 "
    "Message Digest Algorithm)": (
        "third_party/dxbc/DXBCChecksum.cpp",
        "// Copyright 2008-2016",
        "** documentation and/or software.",
    ),
    "microprofile": (
        "third_party/microprofile/microprofile.h",
        "// This is free and unencumbered",
        "// For more information",
    ),
    "RenderDoc API header": (
        "third_party/renderdoc/renderdoc_app.h",
        "* The MIT License",
        "* THE SOFTWARE.",
    ),
    "Rijndael (Rijmen, Bosselaers, Barreto)": (
        "third_party/crypto/rijndael-alg-fst.c",
        "* rijndael-alg-fst.c",
        "* EVEN IF ADVISED",
    ),
    "SHA-256 (Stephan Brumme, zlib license)": (
        "third_party/crypto/sha256.cpp",
        "// sha256.cpp",
        "// Altered for use",
    ),
    "stb": (
        "third_party/stb/stb_image.h",
        "This software is available under 2 licenses",
        "WITH THE SOFTWARE OR THE USE",
    ),
    "TinySHA1": (
        "third_party/crypto/TinySHA1.hpp",
        "* TinySHA1 - a header only",
        "* Modified for use",
    ),
}


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8", errors="replace") as f:
        return f.read()


def excerpt(path, first, last):
    lines = read(path).splitlines()
    start = next((i for i, line in enumerate(lines) if first in line), None)
    if start is not None:
        for end in range(start, len(lines)):
            if last in lines[end]:
                return "\n".join(lines[start : end + 1])
    sys.exit(f"collect.py: the license of {path} was not found in it")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    commit = subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True
    ).strip()

    sections = {
        name: "\n\n".join(read(path).strip("\n") for path in paths)
        for name, paths in FILES.items()
    }
    sections.update({name: excerpt(*where) for name, where in EXCERPTS.items()})

    line = "=" * 80
    out = [
        "Licenses of the third-party components in XWK",
        "",
        "XWK itself and Xenia Canary, its base: see LICENSE.",
        "",
        "FFmpeg, libmspack and libusb are under the GNU Lesser General Public License.",
        "The complete source of this build, with these libraries and the build scripts,",
        "is available to change them and build XWK again:",
        f"  {REPOSITORY}/tree/{commit}",
        "  (git clone --recurse-submodules; see docs/building.md)",
        "",
        "Components:",
    ]
    names = sorted(sections, key=str.lower)
    out += [f"  - {name}" for name in names]
    for name in names:
        out += ["", line, name, line, "", sections[name]]
    with open(sys.argv[1], "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print(f"{sys.argv[1]}: {len(names)} components")


if __name__ == "__main__":
    main()
