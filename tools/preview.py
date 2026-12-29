"""Encode the native C++ renderer's raw RGB frames as PNG files."""
from pathlib import Path
import struct
import zlib

def png(width, height, rgb):
    assert len(rgb) == width * height * 3

    def chunk(name, data):
        return (struct.pack(">I", len(data)) + name + data +
                struct.pack(">I", zlib.crc32(name + data)))

    header = struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)
    stride = width * 3
    rows = b"".join(b"\0" + rgb[i:i+stride] for i in range(0, len(rgb), stride))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))

def animated_png(width, height, frames):
    # Encode the frames captured directly from Octet, six TWL ticks per frame.
    def chunk(name, data):
        return (struct.pack(">I", len(data)) + name + data +
                struct.pack(">I", zlib.crc32(name + data)))

    header = struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)
    out = bytearray(b"\x89PNG\r\n\x1a\n")
    out.extend(chunk(b"IHDR", header))
    out.extend(chunk(b"acTL", struct.pack(">II", len(frames), 0)))
    sequence = 0
    stride = width * 3
    for i, rgb in enumerate(frames):
        assert len(rgb) == width * height * 3
        out.extend(chunk(b"fcTL", struct.pack(">5I2H2B", sequence, width, height, 0, 0, 1, 10, 0, 0)))
        sequence += 1
        pixels = zlib.compress(b"".join(b"\0" + rgb[n:n+stride] for n in range(0, len(rgb), stride)), 9)
        if not i:
            out.extend(chunk(b"IDAT", pixels))
        else:
            out.extend(chunk(b"fdAT", struct.pack(">I", sequence) + pixels))
            sequence += 1
    out.extend(chunk(b"IEND", b""))
    return out


if __name__ == "__main__":
    Path("docs").mkdir(exist_ok=True)
    Path("assets/banner.png").write_bytes(png(256, 128, Path("build/banner.rgb").read_bytes()))
    frames = [Path(f"build/animated{i}.rgb").read_bytes() for i in range(12)]
    assert len(set(frames)) >= 5 and frames[-1] == frames[0]
    Path("docs/dsi-animation.png").write_bytes(animated_png(400, 492, frames))
    # Synthetic frames should never overwrite the real-icon README gallery.
    for group in ("palette", "palette-ctr"):
        for i in range(6):
            pixels = Path(f"build/{group}{i}.rgb").read_bytes()
            Path(f"build/{group}{i}.png").write_bytes(png(400, 492, pixels))
    for name in "boot empty browse grid settings list review dsi deleting report locked error icon english system warning grid-en review-en list-en nds-settings nds-files nds-setup nds-confirm nds-result".split():
        pixels = Path(f"build/{name}.rgb").read_bytes()
        if name == "icon":
            Path("assets/icon.png").write_bytes(png(48, 48, pixels))
        else:
            Path(f"build/{name}.png").write_bytes(png(400, 492, pixels))
