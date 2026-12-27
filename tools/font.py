"""Regenerate the optional pre-rendered Rubik atlas. No Python required for a 3DS build."""
from hashlib import sha256
from pathlib import Path
import struct
import urllib.request
from PIL import ImageFont

source = Path("build/fonts/rubik.ttf")
if not source.exists():
    source.parent.mkdir(parents=True, exist_ok=True)
    urllib.request.urlretrieve("https://raw.githubusercontent.com/google/fonts/main/ofl/rubik/Rubik%5Bwght%5D.ttf", source)
assert sha256(source.read_bytes()).hexdigest() == "1b3a7437ba2af80e465e773ed60c5036d1ba6ace492d89046dbcf18fb31e4e88"
points = sorted({*range(32, 127), *range(160, 384), *map(ord, "–—’“”•…™←↑→↓✓−×‼")})
faces = [(11, 520), (12, 470), (13, 480), (14, 575), (16, 600), (18, 660), (24, 710)]
table = bytearray(struct.pack("<I", len(points)))
table += struct.pack("<%dI" % len(points), *points)
pixels = bytearray()
start = len(table) + len(faces) * len(points) * 12
for size, weight in faces:
    font = ImageFont.truetype(str(source), size)
    font.set_variation_by_axes([weight])
    for cp in points:
        mask, (left, top) = font.getmask2(chr(cp), mode="L", anchor="ls")
        table += struct.pack("<IHbbBBxx", start + len(pixels), round(font.getlength(chr(cp)) * 64),
                             left, top, *mask.size)
        pixels += bytes(mask)
assert start == len(table)
Path("assets/font.bin").write_bytes(table + pixels)
print(f"Rubik: {len(points)} glyphs x {len(faces)} sizes, {len(table) + len(pixels)} bytes")
