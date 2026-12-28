"""Build the SD and GitHub archives or validate an existing Octet release."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct
import wave
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
BUILD = ROOT / "build"
TITLE = 0x000400000EC76100
VERSION = (2 << 10) | (1 << 4)
RELEASE = ("Octet.3dsx", "Octet.cia", "Octet.3ds", "Octet-SD.zip")


def check(ok, description):
    if not ok:
        raise ValueError(description)


def check_model(banner):
    check(banner[:4] == b"CBMD", "HOME model")
    start, = struct.unpack_from("<I", banner, 8)
    end, = struct.unpack_from("<I", banner, 0x84)
    stream = memoryview(banner)[start:end]
    header, = struct.unpack_from("<I", stream)
    size = header >> 8
    check(header & 255 == 0x11 and 0 < size <= 512 * 1024, "CGFX compression and size")
    # LZ11 flags cover eight literals or back-references, most significant bit first.
    data = bytearray()
    pos = 4
    while len(data) < size:
        flags = stream[pos]
        pos += 1
        for bit in range(7, -1, -1):
            if len(data) >= size:
                break
            if flags & (1 << bit):
                kind = stream[pos] >> 4
                width = 3 if kind == 0 else 4 if kind == 1 else 2
                command = int.from_bytes(stream[pos:pos+width], "big")
                pos += width
                count = (command >> 12) + 1
                if kind == 0:
                    count = ((command >> 12) & 0xFF) + 0x11
                if kind == 1:
                    count = ((command >> 12) & 0xFFFF) + 0x111
                distance = (command & 4095) + 1
                check(distance <= len(data) and count <= size - len(data), "Invalid model stream")
                for _ in range(count):
                    data.append(data[-distance])
            else:
                data.append(stream[pos])
                pos += 1
    check(data == (ROOT / "assets/banner.cgfx").read_bytes(), "Embedded model differs from CGFX")
    check(data.startswith(b"CGFX") and b"CMDL" in data and b"Mint0" in data, "Missing 3D geometry")
    print(f"OK - HOME geometry, {len(data)} B CGFX")


def check_jingle(banner):
    check_model(banner)
    offset = struct.unpack_from("<I", banner, 0x84)[0]
    check(offset > 0 and banner[offset:offset+4] == b"CWAV", "HOME sound offset")
    audio = banner[offset:]
    info, = struct.unpack_from("<I", audio, 0x18)
    data, = struct.unpack_from("<I", audio, 0x24)
    check(audio[info:info+4] == b"INFO" and audio[data:data+4] == b"DATA", "CWAV sections")
    codec, loop = struct.unpack_from("<BB", audio, info + 8)
    rate, _, count, _, channels = struct.unpack_from("<5I", audio, info + 12)
    check(codec == 1 and not loop and channels == 2, "Expected non-looping PCM16 stereo")
    with wave.open(str(ROOT / "assets/jingle.wav"), "rb") as wav:
        check(wav.getnframes() == count and rate == wav.getframerate() and
              wav.getnchannels() == channels and wav.getsampwidth() == 2, "Jingle format")
        pcm = wav.readframes(count)
    check(0 < count <= 3 * rate and any(pcm), "Silent or empty jingle")
    for ch in range(channels):
        ref, = struct.unpack_from("<I", audio, info + 36 + ch * 8)
        relative, = struct.unpack_from("<I", audio, info + 28 + ref + 4)
        start = data + 8 + relative
        expected = b"".join(pcm[i:i+2] for i in range(2 * ch, len(pcm), 2 * channels))
        check(audio[start:start+len(expected)] == expected, f"CWAV channel {ch} differs from WAV")
    print(f"OK - HOME jingle {count / rate:.2f} s, {channels} channels, {rate} Hz")


def check_launchers(from_build=False):
    app = (DIST / "Octet.3dsx").read_bytes()
    magic, header, relocs, _, _, code, ro, data, bss, icon, length = struct.unpack_from("<4sHH8I", app)
    check(magic == b"3DSX" and header >= 44 and relocs == 8, "Unexpected 3DSX layout")
    check(icon >= header + code + ro + data - bss and icon + length <= len(app), "3DSX segments")
    smdh = app[icon:icon+length]
    check(len(smdh) == 0x36C0 and smdh[:4] == b"SMDH", "Missing or invalid SMDH")
    for slot in (1, 2):
        pos = 8 + slot * 512
        title = smdh[pos:pos+128].decode("utf-16-le").rstrip("\0")
        check(title == "Octet", f"Title in language {slot}")
    check(any(smdh[0x24C0:]), "Empty icon")
    cia = (DIST / "Octet.cia").read_bytes()
    header, _, _, cert, ticket, tmd, meta, content = struct.unpack_from("<IHHIIIIQ", cia)

    def align(n):
        return (n + 63) & ~63

    tmd_start = align(header) + align(cert) + align(ticket)
    content_start = tmd_start + align(tmd)
    check(content_start + align(content) + meta == len(cia), "CIA sections")
    check(struct.unpack_from(">Q", cia, tmd_start + 0x18C)[0] == TITLE, "CIA title ID")
    check(struct.unpack_from(">H", cia, tmd_start + 0x1DC)[0] == VERSION, "CIA version")
    ncch = cia[content_start:content_start + content]
    check(sha256(ncch).digest() == cia[tmd_start+0xB14:tmd_start+0xB34], "Content checksum")
    check(sha256(ncch[0x200:0x600]).digest() == ncch[0x160:0x180], "Exheader checksum")
    check(ncch[0x100:0x104] == b"NCCH" and struct.unpack_from("<Q", ncch, 0x118)[0] == TITLE,
          "Program ID")
    check(ncch[0x150:0x15a] == b"CTR-P-OCTE", "Product code")
    for service in (b"am:u", b"cfg:u", b"fs:USER"):
        check(service in ncch[0x400:0x600], f"Missing service {service!r}")

    card = (DIST / "Octet.3ds").read_bytes()
    check(card[256:260] == b"NCSD" and struct.unpack_from("<Q", card, 0x108)[0] == TITLE,
          "3DS cartridge header")
    part, units = struct.unpack_from("<II", card, 0x120)
    check(part >= 1 and (part + units) * 512 <= len(card), "3DS partition bounds")
    check(card[part*512:(part+units)*512] == ncch, "3DS and CIA program differ")
    start, size = struct.unpack_from("<II", ncch, 0x1A0)
    exefs = ncch[start * 512:(start + size) * 512]
    check(sha256(exefs[:512]).digest() == ncch[0x1C0:0x1E0], "ExeFS directory checksum")
    files = {}
    for n in range(10):
        name, offset, length = struct.unpack_from("<8sII", exefs, n * 16)
        if length:
            check(offset + length + 512 <= len(exefs), "ExeFS bounds")
            payload = exefs[512 + offset:512 + offset + length]
            check(sha256(payload).digest() == exefs[480-n*32:512-n*32], "ExeFS file checksum")
            files[name.rstrip(b"\0")] = payload
    check(files.get(b"icon") == smdh and files.get(b".code"), "CIA icon/code")
    # The 3DSX and CIA ship the same embedded, path-free NDS launcher.
    template = struct.pack("<IHHIIII", 0x2020, 0, 0, 0xA00, 0x350, 0xB34, 0x3AC0)
    check(app.count(template) == 1, "Missing or duplicate NDS launcher")
    offset = app.index(template)
    length, = struct.unpack_from("<Q", app, offset + 24)
    shortcut = app[offset:offset+0x3900+length+0x3AC0]
    check(shortcut[0x3A50:0x3A5A] == b"CTR-H-ONDF" and
          shortcut.count(b"OCTET_NDS_PATH_2_1" + bytes(238)) == 1, "Shortcut template layout")
    if from_build:
        check(shortcut == (BUILD / "shortcut.cia").read_bytes(), "Embedded launcher")
        check(smdh == (BUILD / "Octet.smdh").read_bytes(), "3DSX metadata")
        check(files.get(b"banner") == (BUILD / "Octet.bnr").read_bytes(), "HOME banner")
    check_jingle(files[b"banner"])
    print(f"OK - 3DSX, 3DS/CCI, CIA, ExeFS, ID {TITLE:016X}, v{VERSION}")
    return smdh


def archive(path, entries):
    with ZipFile(path, "w", compression=ZIP_DEFLATED, compresslevel=9) as output:
        for location, name in entries:
            check(location.is_file() and not location.is_symlink(), f"Not a file: {location}")
            info = ZipInfo(name, (2026, 12, 29, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            output.writestr(info, location.read_bytes(), compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(path) as output:
        check(len(output.namelist()) == len(set(output.namelist())), "Duplicate ZIP entries")
        check(output.testzip() is None, "ZIP verification")
        for location, name in entries:
            check(output.read(name) == location.read_bytes(), f"Archive mismatch for {name}")


def checksums(paths):
    return "".join(sha256(p.read_bytes()).hexdigest() + "  " + p.name + "\n" for p in paths)


def verify(smdh):
    expected = {
        "3ds/Octet/Octet.3dsx": (DIST / "Octet.3dsx").read_bytes(),
        "3ds/Octet/Octet.smdh": smdh,
        "3ds/Octet/OFL-Rubik.txt": (ROOT / "assets/OFL-Rubik.txt").read_bytes(),
        "3ds/Octet/README.txt": (ROOT / "docs/quick-start.en.txt").read_bytes(),
        "3ds/Octet/LISEZ-MOI.txt": (ROOT / "docs/quick-start.fr.txt").read_bytes(),
    }
    with ZipFile(DIST / "Octet-SD.zip") as sd:
        check(sorted(sd.namelist()) == sorted(expected), "SD archive layout")
        for name, payload in expected.items():
            check(sd.read(name) == payload, f"SD file mismatch for {name}")
    check((DIST / "SHA256SUMS.txt").read_text("ascii") == checksums([DIST / p for p in RELEASE]),
          "Release checksums")
    print("OK - SD layout and SHA-256 checksums")


def package():
    smdh = check_launchers(from_build=True)
    sd = DIST / "Octet-SD.zip"
    source = DIST / "Octet-sources.zip"
    github = DIST / "Octet-GitHub.zip"
    archive(sd, [(DIST / "Octet.3dsx", "3ds/Octet/Octet.3dsx"),
                 (BUILD / "Octet.smdh", "3ds/Octet/Octet.smdh"),
                 (ROOT / "assets/OFL-Rubik.txt", "3ds/Octet/OFL-Rubik.txt"),
                 (ROOT / "docs/quick-start.en.txt", "3ds/Octet/README.txt"),
                 (ROOT / "docs/quick-start.fr.txt", "3ds/Octet/LISEZ-MOI.txt")])
    paths = [ROOT / f for f in (".gitattributes", ".gitignore", ".github/workflows/checks.yml",
                                "Makefile", "README.md", "CHANGELOG.md",
                                "docs/quick-start.en.txt", "docs/quick-start.fr.txt")]
    for directory, patterns in {
        "assets": ("*.png", "*.rsf", "*.bin", "*.txt", "*.wav", "*.cgfx"),
        "forwarder": ("*.c", "*.S", "*.md"), "third_party/sha-2": ("*.h", "*.c", "*.md"),
        "src": ("*.cpp", "*.S"), "include": ("*.hpp", "*.h"),
        "tests": ("*.cpp", "*.hpp"), "tools": ("*.py",), "docs": ("*.png", "*.md")
    }.items():
        for pattern in patterns:
            paths.extend(sorted((ROOT / directory).glob(pattern)))
    entries = [(p, "Octet/" + p.relative_to(ROOT).as_posix()) for p in paths]
    archive(source, entries)
    release = [DIST / f for f in RELEASE]
    sums = DIST / "SHA256SUMS.txt"
    sums.write_bytes(checksums(release).encode("ascii"))
    verify(smdh)
    archive(github, entries + [(p, "Octet/dist/" + p.name) for p in release + [sums]])
    (DIST / "ARCHIVE-SHA256.txt").write_bytes(checksums([source, github]).encode("ascii"))
    print("OK - " + ", ".join(f"{p.name} ({p.stat().st_size} B)" for p in release + [source, github]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="Validate existing packages without rebuilding")
    if parser.parse_args().verify:
        verify(check_launchers())
    else:
        package()
