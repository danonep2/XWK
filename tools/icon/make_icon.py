"""Generate the XWK icon (all PNG sizes in assets/icon and the Windows .ico).

Design: rounded square with a blue gradient and a white "lens" (ring plus dot),
like a camera sensor. Pure Python, no image libraries needed.

Usage (from the repository root): python tools/icon/make_icon.py assets/icon
"""
import math
import struct
import sys
import zlib
from pathlib import Path


def render(size):
    s = float(size)
    radius = 0.22 * s
    ring_r = 0.30 * s
    ring_w = 0.075 * s
    dot_r = 0.10 * s
    c = s / 2.0
    top = (0x2E, 0xA8, 0xE6)
    bottom = (0x1B, 0x3F, 0x8F)
    rows = []
    for y in range(size):
        py = y + 0.5
        t = py / s
        bg = tuple(top[i] + (bottom[i] - top[i]) * t for i in range(3))
        row = bytearray([0])  # PNG filter: none
        for x in range(size):
            px = x + 0.5
            # Rounded square signed distance.
            qx = abs(px - c) - (c - radius)
            qy = abs(py - c) - (c - radius)
            outside = math.hypot(max(qx, 0.0), max(qy, 0.0))
            d_box = outside + min(max(qx, qy), 0.0) - radius
            a_box = min(max(0.5 - d_box, 0.0), 1.0)
            if a_box <= 0.0:
                row += b"\0\0\0\0"
                continue
            r = math.hypot(px - c, py - c)
            d_ring = abs(r - ring_r) - ring_w / 2.0
            d_dot = r - dot_r
            a_white = min(max(0.5 - min(d_ring, d_dot), 0.0), 1.0)
            col = [bg[i] * (1 - a_white) + 255 * a_white for i in range(3)]
            row += bytes([int(col[0] + 0.5), int(col[1] + 0.5),
                          int(col[2] + 0.5), int(a_box * 255 + 0.5)])
        rows.append(bytes(row))
    return b"".join(rows)


def png(size):
    raw = render(size)

    def chunk(kind, data):
        body = kind + data
        return (struct.pack(">I", len(data)) + body +
                struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def ico(images):
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    data = b""
    for size, blob in images:
        dim = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(blob),
                               offset + len(data))
        data += blob
    return header + entries + data


def main():
    out = Path(sys.argv[1])
    cache = {}
    main_sizes = [16, 32, 48, 64, 128, 256, 512, 1024]
    extra_sizes = [36, 57, 60, 70, 72, 76, 96, 114, 120, 144, 150, 152, 180,
                   192, 310]
    for size in main_sizes:
        cache[size] = png(size)
        (out / f"{size}.png").write_bytes(cache[size])
    for size in extra_sizes:
        (out / "extra" / f"{size}.png").write_bytes(png(size))
    ico_sizes = [256, 128, 64, 48, 32, 16]
    (out / "icon.ico").write_bytes(ico([(s, cache[s]) for s in ico_sizes]))


if __name__ == "__main__":
    main()
