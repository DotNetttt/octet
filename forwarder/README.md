# NDS shortcuts

Octet builds a small Nintendo 3DS application that opens a DS file from the SD card. The shortcut includes the path, a localized name and an icon. Game and save data stay in their original files. The installed shortcut occupies a regular 3DS application slot.

## Setup

1. Follow the [YANBF forwarder pack instructions](https://db.universal-team.net/3ds/yanbf) and install its `bootstrap.cia`. The [NTR Forwarder pack](https://github.com/RocketRobz/NTR_Forwarder/releases) supplies the SD files for nds-bootstrap. Keep `/_nds/ntr-forwarder/sdcard.nds` in place.
2. Open **Settings → Create NDS forwarder**. Select a folder or file with **A** or the stylus. **L/R** and **Left/Right** change pages. **B** goes up one level. **SELECT** returns to Settings.
3. Review the source location, game name, icon and proposed title ID. Press **A** for `/cias/Octet-<title-id>.cia` or **X** to install directly. Direct installation requires an identified host, the YANBF bootstrap title and the SD loader. System permissions may still prevent it. You can export a CIA without the pack.
4. Keep the .nds file at the displayed path. To move it later, create a new shortcut for its new location. Remove an old shortcut from the Nintendo 3DS tab only after checking its ID.

The browser starts at `/roms/nds` or the SD root. It shows folders and .nds files, excludes hidden names and supports up to 4,096 entries in one folder. The selected path including `sd:` must fit in 255 UTF-8 bytes. Shortcuts reuse the first DS icon frame. A bannerless homebrew uses the filename and Octet icon. If the ID is occupied, rename or move the source file to select a different path. If an export already exists, use the existing CIA or move it aside.

## Implementation and credits

- [NDSForwarder](https://github.com/MechanicalDragon0687/ndsForwarder) by MechanicalDragon0687 inspired the on-console selection workflow. Octet uses its own browser and launcher.
- [YANBF](https://github.com/YANBForwarder/YANBF) by lifehackerhansol and contributors defines the 3DS-to-DS handoff. The launcher checks the selected file and helper, writes one UTF-8 path to `/_nds/ntr-forwarder/path.txt` and requests the installed bootstrap through libctru. The pack, third-party loaders and games are separate downloads.
- [launcher.c](launcher.c) and [path.S](path.S) build the embedded launcher. [nds.cpp](../src/nds.cpp) checks the selected file and live title inventory. [shortcut.cpp](../src/shortcut.cpp) fills the launcher’s path and HOME metadata. It accepts only the build-time template bundled with Octet.
- The package writer uses [Alain Mosnier’s SHA-256 implementation](https://github.com/amosnier/sha-2/tree/565f65009bdd98267361b17d50cddd7c9beb3e6c) for content checksums under the [0BSD license](../third_party/sha-2/LICENSE.md). The two source files are unmodified.
- See [build notes](../docs/BUILD.md) and [test results](../docs/TESTING.md) for reproduction and hardware limitations.
