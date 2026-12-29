# Building Octet 2.2.0

The release uses devkitARM r68 with libctru 2.7.0, GNU Make, Python 3, bannertool 1.2.3 and makerom 0.19.0 with the version fix below. The host checks need C99 and C++17 compilers and a GNU-compatible assembler. All build paths are relative to the repository root.

```sh
make -j4 release
make tests
make preview PYTHON=python3
make package PYTHON=python3
python3 tools/package.py --verify
```

The embedded [DSiWare launcher](../forwarder/README.md) is built by makerom with `-srl` from the checked-in [SD template](../third_party/nds-forwarder/README.md). The 3DSX and the CIA/CCI include the same six offline files in RomFS. These targets require no network access. Set `MAKEROM=/path/to/makerom` for all three formats and `BANNERTOOL=/path/to/bannertool` for the CIA and CCI.

`make tests` runs without devkitPro. A release checkout uses the launcher inside the tracked 3DSX. A source-only checkout still exercises browsing and error handling. `make package` tests the freshly built launcher with a simulated installer. Test files stay in `build/`.

The [forwarder checks](../tools/check_forwarder.py) verify the original files against the pinned digests, parse both RomFS directories, compare the launcher in each format and independently check the generated test shortcut. Update the source links, template checks and digests together when upgrading a component.

## makerom 0.19.0

The stock Windows build tested here wrote version 2048 when given `-ver 2064`. Its program version macros have the same names as two title version indices in `user_settings.c`. We built [Project_CTR at d52c2b0](https://github.com/3DSGuy/Project_CTR/tree/d52c2b0e788c2d085763d7c5dcc4b2edd9ffb7d8/makerom) with those program version macros renamed. No other changes are needed. Skip this step if your tool writes version 2080 correctly.

From the Octet root, on a POSIX host with the [makerom prerequisites](https://github.com/3DSGuy/Project_CTR/blob/d52c2b0e788c2d085763d7c5dcc4b2edd9ffb7d8/makerom/BUILDING.md) installed, use a fresh checkout for this command.

```sh
git clone https://github.com/3DSGuy/Project_CTR.git build/Project_CTR
git -C build/Project_CTR checkout d52c2b0e788c2d085763d7c5dcc4b2edd9ffb7d8
cd build/Project_CTR/makerom
python3 - <<'PY'
from pathlib import Path
for name in ("src/version.h", "src/user_settings.c"):
    path = Path(name)
    lines = path.read_text().splitlines(keepends=True)
    for i, line in enumerate(lines):
        if line.startswith("#define VER_") or "APP_NAME, VER_MAJOR, VER_MINOR" in line:
            lines[i] = line.replace("VER_", "MAKEROM_VER_")
    path.write_text("".join(lines))
PY
make -j4 deps
make -j4
cd ../../..
make package PYTHON=python3 MAKEROM=build/Project_CTR/makerom/bin/makerom
```

For Octet, `(2 << 10) | (2 << 4)` is 2080. The title ID remains `000400000EC76100`. If you change packaging tools, rebuild the CIA targets before running the verifier.

## Optional 3D model rebuild

The banner uses [skyfloogle/pycgfx](https://github.com/skyfloogle/pycgfx/tree/6c2e0cd53a5f4c3265b9aa9a1f30806f8291116e). Ordinary builds use the checked-in `assets/banner.cgfx`. To regenerate it, use a Python 3.12+ virtual environment with `gltflib` and `Pillow` installed.

```sh
git clone https://github.com/skyfloogle/pycgfx.git build/pycgfx
git -C build/pycgfx checkout 6c2e0cd53a5f4c3265b9aa9a1f30806f8291116e
python3 tools/banner.py
python3 build/pycgfx/main.py build/octet.gltf assets/banner.cgfx
```

The generator builds three beveled plates with a through-hole in the top plate. The glTF file can be inspected with the converter’s HOME Menu camera. The package check decompresses the banner resource and compares the embedded geometry to the CGFX file. The flat PNG remains available for external catalogs.
