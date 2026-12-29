# NDS shortcuts

## Create a shortcut

1. Open **Settings → Create NDS forwarder**. Octet starts in `/roms/nds` if it exists. Otherwise it opens the SD root.
2. Select a folder or a `.nds` file with **A** or the stylus. **L/R** and **Left/Right** change pages. **B** goes up one level.
3. Review the title, icon, path and proposed ID. Press **A** or tap **Install**. Leave the card inserted until the result appears.
4. Press **SELECT** to return to Settings. The library refreshes once after successful installations. New shortcuts appear under **DSiWare** and on the HOME Menu.

Keep the original file at the displayed location. A shortcut points to that path and stores only launch information, artwork and names. Existing shortcuts made with Octet 2.1.0 keep their original launch method.

If the Homebrew Launcher host ID is unknown, installed titles remain read-only. The forwarder browser can still add a new DSiWare ID after checking both storage locations. It refuses to replace an existing ID.

## What happens on first use

On a homebrew-enabled 3DS or 2DS, Octet can prepare a card that has no DS software installed. It copies up to 3,922,068 bytes from the app to `/_nds/`. The bundled files work offline. Octet preserves existing files, including customized settings and other versions of nds-bootstrap.

When the shortcut starts, it runs `sd:/_nds/ntr-forwarder/sdcard.nds`. This helper uses nds-bootstrap to start the selected file. Game compatibility depends on the software and the installed DS tools. The [bundled files and source links](../third_party/nds-forwarder/README.md) include all version details.

## If installation stops

- **Title ID already in use** means Octet found a matching installed title. It leaves that title untouched. DS titles normally reuse their four-character game code. Homebrew with a missing or shared placeholder code gets a stable ID based on its file path.
- **Invalid path** can mean the full path exceeds 255 UTF-8 bytes including `sd:`. Shorten it before installing. The browser hides dot files and lists up to 4,096 entries per directory.
- **Invalid DS file on the SD card** means a required path contains a directory or a truncated program. Back up the card and check the files in `/_nds/`. Octet never overwrites an existing installation.
- **Not enough space** can refer to the SD card or the DSiWare partition. Octet reports them separately.

## Source guide

| File | Responsibility |
| --- | --- |
| [src/forwarder.cpp](../src/forwarder.cpp) and [src/forwarder_ui.cpp](../src/forwarder_ui.cpp) | Navigation, confirmation, result and library refresh |
| [src/nds.cpp](../src/nds.cpp) | SD listing, DS metadata, path validation and title ID checks |
| [src/nds_files.cpp](../src/nds_files.cpp) | Offline setup, free space and staged file copies |
| [src/shortcut.cpp](../src/shortcut.cpp) | DSiWare template, localized banner, animation, path and checksums |
| [src/console.cpp](../src/console.cpp) | RomFS mounting and installation through libctru |
| [tests/forwarder.cpp](../tests/forwarder.cpp) | Synthetic DS headers, isolated SD directory and recording installer |

Octet uses the template shipped by [MechanicalDragon0687’s NDSForwarder](https://github.com/MechanicalDragon0687/NDSForwarder). The launcher and DS support files come from [RocketRobz’s NTR Forwarder](https://github.com/RocketRobz/NTR_Forwarder) and [DS-Homebrew’s nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap). The installer only accepts Octet’s generated user DSiWare shortcut. Octet never reads a CIA from the SD card for installation.
