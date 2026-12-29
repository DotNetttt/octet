"""Verify the offline DS files, template and generated demo shortcut."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

VENDOR = Path(__file__).resolve().parents[1] / "third_party/nds-forwarder"
NOTICES = ("README.md", "GPL-2.0.txt", "GPL-3.0.txt")
SD_FILES = ("nds-bootstrap-release.nds", "nds-bootstrap-hb-release.nds",
            "ntr-forwarder/sdcard.nds", "nds-bootstrap.ini", "ntr_forwarder.ini",
            "release-bootstrap.ver")
BUNDLED = ("template/sdcard.nds", "template/sdcard.fwd") + tuple(
    "romfs/_nds/" + name for name in SD_FILES)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def verify_vendor():
    lines = (VENDOR / "SHA256SUMS.txt").read_text("ascii").splitlines()
    expected = set(BUNDLED + NOTICES[1:])
    for line in lines:
        digest, name = line.split("  ")
        require(name in expected, f"Unexpected vendor entry {name}")
        expected.remove(name)
        require(sha256((VENDOR / name).read_bytes()).hexdigest() == digest,
                f"Modified DS component {name}")
    require(not expected, f"Unverified files {expected}")


def read_romfs(data):
    """Read the plain directory and file tables of a 3DS RomFS."""
    header, _, _, dirs, dir_size, _, _, files, file_size, content = unpack_from("<10I", data)
    require(header == 40 and content <= len(data), "RomFS header")
    names = {}
    pos = 0
    while pos < dir_size:
        start = dirs + pos
        parent, _, _, _, _, size = unpack_from("<6I", data, start)
        name = data[start+24:start+24+size].decode("utf-16-le")
        names[pos] = names[parent] + name + "/" if pos else ""
        pos += 24 + ((size + 3) & ~3)
    require(pos == dir_size, "RomFS directory table")

    result = {}
    pos = 0
    while pos < file_size:
        start = files + pos
        parent, _, offset, length, _, size = unpack_from("<IIQQII", data, start)
        name = names[parent] + data[start+32:start+32+size].decode("utf-16-le")
        first = content + offset
        require(name not in result and first + length <= len(data), f"Invalid RomFS file {name}")
        result[name] = data[first:first+length]
        pos += 32 + ((size + 3) & ~3)
    require(pos == file_size, "RomFS file table")
    return result


def uncompress_code(code):
    """Unpack makerom's backwards LZ stream to compare the embedded launcher."""
    layout, extra = unpack_from("<II", code, len(code) - 8)
    start = len(code) - (layout & 0xFFFFFF)
    src = len(code) - (layout >> 24)
    require(0 <= start < src <= len(code) - 8 and extra < 8 * 1024**2, "Code footer")
    out = bytearray(code) + bytes(extra)
    dest = len(out)
    while src > start:
        src -= 1
        flags = code[src]
        for bit in reversed(range(8)):
            if src == start:
                break
            if flags & (1 << bit):
                src -= 2
                token, = unpack_from("<H", code, src)
                distance = (token & 4095) + 3
                length = (token >> 12) + 3
                require(src >= start and dest >= length and dest + distance <= len(out),
                        "Invalid code back-reference")
                for _ in range(length):
                    dest -= 1
                    out[dest] = out[dest + distance]
            else:
                src -= 1
                dest -= 1
                out[dest] = code[src]
    require(dest == start, "Decompressed code size")
    return out


def verify_forwarders(app, ncch, code):
    verify_vendor()
    expected = {"_nds/" + name: (VENDOR / "romfs/_nds" / name).read_bytes() for name in SD_FILES}
    offset, = unpack_from("<I", app, 40)
    require(read_romfs(app[offset:]) == expected, "3DSX offline files")
    start, size = unpack_from("<II", ncch, 0x1B0)
    romfs = ncch[start * 512:(start + size) * 512]
    require(romfs[:4] == b"IVFC", "Missing CIA RomFS")
    block_bits, = unpack_from("<I", romfs, 0x4C)
    require(block_bits == 12, "Unexpected RomFS block size")
    require(read_romfs(romfs[1 << block_bits:]) == expected, "CIA offline files")

    srl = (VENDOR / "template/sdcard.nds").read_bytes()
    require(app.count(srl) == 1, "Missing or duplicate SD launcher")
    offset = app.index(srl)
    template = app[offset-0x3900:offset+len(srl)]
    require(unpack_from("<IHHIIIIQ", template) ==
            (0x2020, 0, 0, 0xA00, 0x350, 0xB34, 0, len(srl)), "DSiWare template layout")
    require(srl.startswith(b"sd:/<<<Start NDS Path", 0x1D6A0), "SD path placeholder")
    program = uncompress_code(code) if ncch[0x20D] & 1 else code
    require(program.count(template) == 1, "CIA and 3DSX launchers differ")
    print(f"OK - DSiWare launcher and {len(expected)} offline files in each format")
    return template


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xA001 if crc & 1 else 0)
    return crc


def verify_demo(package):
    """Independently verify the output of the isolated C++ install callback."""
    tmd = package[0x2DC0:0x2DC0+0xB34]
    srl = package[0x3900:]
    target = b"\x00\x04\x80\x04WM2J"
    require(package[0x2A40+0x1DC:0x2A40+0x1E4] == tmd[0x18C:0x194] == target, "Demo ID")
    require(len(srl) == 0x2EE00 and srl[0x230:0x238] == b"J2MW\x04\x00\x03\x00", "Demo SRL")
    require(srl.startswith(b"sd:/roms/nds/Nova Hop.nds\0", 0x1D6A0), "Demo file path")
    require(sha256(srl).digest() == tmd[0xB14:0xB34], "Content digest")
    require(sha256(tmd[0xB04:0xB34]).digest() == tmd[0x208:0x228], "Content record digest")
    require(sha256(tmd[0x204:0xB04]).digest() == tmd[0x1E4:0x204], "Content table digest")
    require(crc16(srl[:0x15E]) == unpack_from("<H", srl, 0x15E)[0], "DS header CRC")
    banner = srl[0x2CA00:0x2CA00+0x23C0]
    checks = [crc16(banner[0x20:end]) for end in (0x840, 0x940, 0xA40)]
    checks.append(crc16(banner[0x1240:]))
    require(tuple(checks) == unpack_from("<4H", banner, 2), "DS banner CRCs")
    print("OK - Demo target, file path, metadata, banner and header")
