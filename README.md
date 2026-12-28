# Octet

**Nintendo 3DS and DSiWare title manager** · [Changelog](CHANGELOG.md) · [Test results](docs/TESTING.md)

Octet shows installed sizes, free space and selection totals on a 3DS or 2DS. Switch between an 18-icon grid and a six-row list. Review individual entries before deleting them.

> [!WARNING]
> **Deleting a system title can prevent your console from booting.** Leave system titles hidden if you are unsure. Octet does not back up your NAND or your saves. Read the [3DS Hacks Guide warning](https://wiki.hacks.guide/w/index.php?mobileaction=toggle_view_mobile&title=3DS%3AUninstalling_software) before using system management.

| Nintendo 3DS · Melon | DSiWare · Grape |
| --- | --- |
| ![Mario Kart 7 in a grid of 18 Nintendo 3DS games, with three titles selected](docs/grid-en.png) | ![WarioWare: Snapped! in the DSiWare grid with a purple background](docs/dsi-en.png) |

Octet rendered these previews with [real menu icons](docs/ICONS.md) and sample sizes, versions and storage totals. On your console, Octet reads the icons from installed titles. [Watch the DSi animation test](docs/dsi-animation.png) with original demo artwork.

## Install

Choose one format on a system already set up for homebrew. The SD archive includes [English](docs/quick-start.en.txt) and [French](docs/quick-start.fr.txt) instructions.

- [Octet.cia](dist/Octet.cia?raw=1) installs on the HOME Menu with the [original jingle](assets/jingle.wav). Use your regular CIA installer. The title ID is `000400000EC76100`. If another program already uses that ID, keep it and use the 3DSX.
- [Octet-SD.zip](dist/Octet-SD.zip?raw=1) goes at the root of your SD card. Extract the archive and open Octet in the Homebrew Launcher. A [standalone 3DSX](dist/Octet.3dsx?raw=1) is also included. An unknown host ID puts Octet in read-only mode.
- [Octet.3ds](dist/Octet.3ds?raw=1) is a CCI cartridge image for compatible emulators. Its program content matches the CIA.

[SHA-256 checksums](dist/SHA256SUMS.txt) cover all four downloads. Verification used an isolated Azahar profile, synthetic software and an in-memory service. Physical hardware and authentic DSiWare are untested. See the [test records](docs/TESTING.md).

## Controls and settings

| Button | Action |
| --- | --- |
| L / R | Nintendo 3DS / DSiWare |
| D-pad or Circle Pad | Move between titles. Left and right change pages in list view. |
| ZL / ZR | Previous and next pages on New 3DS |
| Stylus | Swipe across the title details or tap tabs, buttons and the gear |
| A | Toggle a user title or inspect one eligible system title |
| B | Clear the current tab or go back |
| Y | Sort by largest, name or smallest |
| SELECT | Open settings, select a page of user titles or refresh the library |
| X | Review the current tab’s selection |
| START | Quit from the library |

| Nintendo 3DS list · Blueberry | DSiWare list · Mango |
| --- | --- |
| ![Mario Kart 7 and five other games in list view](docs/list-en.png) | ![Dr. Mario Express in the DSiWare list](docs/dsi-list-en.png) |

The language defaults to **System**, with French on French consoles and English elsewhere. Set **Language** to Français or English to override it. Title names switch languages where metadata is available.

Choose **Settings → Accent color** with A, left, right or the stylus. Melon, Kiwi, Mango, Blueberry, Grape and Pitaya each tint both screens, including the backgrounds, menus and selection controls. Switch tabs to see the second shade. Warnings stay red. Octet stores preferences in `sdmc:/3ds/Octet/options.cfg` and imports version 1 settings automatically.

| Settings · Pitaya | System title · Kiwi |
| --- | --- |
| ![Pitaya selected in Settings on a pink background](docs/english.png) | ![A red triangle marks a simulated system service in the 3DS grid](docs/system-en.png) |

Installed sizes come from the AM service. One block is 128 KiB. Only the space reported by the console is shown. Storage reclaimed can differ from the displayed sum. Updates, DLC and demos are separate entries. If a DSiWare banner has no valid animation, Octet uses its static image or a fallback title code. Missing quota information is marked “Space unknown”.

### NDS forwarders

Open **Settings → Create NDS forwarder** to add a HOME Menu shortcut for a `.nds` file on your SD card. The browser starts in `/roms/nds` when available. Choose a file with **A** or the stylus, then check its icon, name and path.

- **A** exports a CIA to `/cias/`. You can install it later.
- **X** installs the shortcut directly when the YANBF launcher is available. **B** goes back and **SELECT** closes the browser.

For playback, install the [YANBF forwarder pack](https://db.universal-team.net/3ds/yanbf) including `bootstrap.cia` and the [nds-bootstrap files](https://github.com/RocketRobz/NTR_Forwarder/releases). Keep the original `.nds` at the same path. Octet refuses to replace an installed title or an existing export.

The file picker was inspired by [NDSForwarder](https://github.com/MechanicalDragon0687/ndsForwarder). Octet builds its [own 3DS launcher](forwarder/README.md) using the [YANBF](https://github.com/YANBForwarder/YANBF) handoff. Shortcuts appear under **Nintendo 3DS**.

### Loading and storage

Octet reads title information in groups of up to 32. Sorting by size gives priority to the visible page. Other icons load while you browse. Sorting by name first loads the names needed for a stable order. After a deletion, Octet checks the updated inventory and reuses unchanged artwork in memory. A manual refresh clears selections and rereads the catalog.

In three trials per version, the median time from emulator launch to the first saved sort command fell from **15.46 s in 1.0.0 to 2.39 s in 2.0.0**. The isolated Azahar profile held 61 user titles and 120 hidden system entries. This is a measurement of initial responsiveness. [Test method and limitations](docs/TESTING.md#startup-timing).

## Delete user titles

1. **Back up your saves.** Deletion is permanent and [can erase associated saves](https://en-americas-support.nintendo.com/app/answers/detail/a_id/570). Keep power connected and the SD card inserted.
2. Select entries with **A** or choose **Select page**. Tabs keep separate selections.
3. Press **X**. Check names, categories, IDs and sizes. Change pages with L/R, the D-pad or a swipe. **B** cancels.
4. Release all buttons and hold **A + X for two seconds**. Hold **B** to stop after the current item. The first error stops the batch.
5. Check the results. Only a fresh enumeration can confirm a removal. Record the ID and error code if a title remains installed or cannot be verified.

| User-title review | System-title warning |
| --- | --- |
| ![User titles reviewed as a group](docs/review-en.png) | ![Separate warning for one system title](docs/warning-en.png) |

## System titles

System titles are hidden by default. To inspect them, toggle **Settings → System titles**. A red warning triangle marks system components. Only recognized internal system categories can be submitted through the dedicated action. A lock marks a protected, unreadable or read-only title.

**Removing a critical component may render the console unusable.** Have a verified NAND backup and a recovery method. System entries cannot be selected in a batch. For one eligible entry, A opens the full title ID and warning. B cancels. Release the controls, then hold **L + R + X together for five seconds** to request deletion. The ordinary A + X command has no effect on that screen. Octet does not mount raw NAND or request ticket deletion.

## Build and verify

Install the [devkitPro 3ds-dev toolchain](https://devkitpro.org/wiki/Getting_Started). Add [makerom](https://github.com/3DSGuy/Project_CTR/releases) and [bannertool](https://github.com/carstene1ns/3ds-bannertool/releases) to your PATH. Override `MAKEROM`, `BANNERTOOL`, `HOSTCXX` or `PYTHON` as needed.

```sh
make -j4 release
make tests
make preview PYTHON=python3
make package PYTHON=python3
python3 tools/package.py --verify
```

`make` alone builds the 3DSX. The tests and previews run with a host C++17 compiler and GNU-compatible assembler. `make preview` writes synthetic stills to `build/` and refreshes the animated test banner. It leaves the README screenshots in place. The package check uses the Python 3 standard library. The source ships with its prebuilt [Rubik](assets/OFL-Rubik.txt) font atlas.

## Repository layout

| Path | Contents |
| --- | --- |
| `src/`, `include/` | C++17 application, renderer, metadata decoders and console service adapter |
| `assets/` | HOME icon, banner, jingle, font atlas, font license and makerom settings |
| `dist/` | Compiled 3DSX, 3DS and CIA, SD archive and SHA-256 checksums |
| `tests/` | In-memory service, safety tests and original demonstration artwork |
| `tools/` | Package checks, font generation and screenshot export |
| `docs/` | Screenshots, installation notes, test results and limitations |
| `.github/workflows/` | Host tests, preview rendering and package verification |

The app reads names, icons and animated banners from installed software. Demonstration graphics and the test backend are compiled only into host programs.

**Credits** · Interface inspired by [Checkpoint](https://github.com/BernardoGiordano/Checkpoint). [Rubik](https://github.com/googlefonts/rubik) is distributed under the [SIL Open Font License 1.1](assets/OFL-Rubik.txt).
