# Octet 2.0.1 verification

[English README](../README.md) · [Essais en français](ESSAIS.md)

**Scope.** Tests ran on the host and in an isolated portable installation of Azahar 2127.1.1. All deletion targets were synthetic entries built for this test. No personal emulator profiles, installed games or physical consoles were used. The behavior of real NAND storage, hardware permissions and authentic DSiWare remains unverified.

## Palette and preview checks in 2.0.1

The CIA installed in an isolated Azahar profile as version 2049. The 3DS build saved French and Mango. The installed CIA restored both settings. A controller recording then cycled through the six palettes on each tab. Captured frames showed the background and menus changing on both screens. The warning triangle stayed red.

The Azahar recorder sometimes failed to finish a video or reported a thread error after Octet called `CloseApplication`. Separate runs without video recording showed the normal APT close request after START in the CIA, 3DS and 3DSX builds.

`make tests` checks a minimum 4.5:1 contrast ratio for the tested foreground and background pairs. `make preview` samples both framebuffers on each tab for every palette, including the settings bars. Its synthetic stills go to `build/`. The [README gallery](ICONS.md) uses a separate PC sample catalog. Those screenshots do not establish that the games ran in Azahar.

## Startup timing

Two builds were launched directly as 3DSX programs in the same Old 3DS emulation profile. The virtual library contained 60 SD applications, one DSiWare entry and 120 hidden system entries. The entries used copies of test homebrew content with distinct title IDs. Both builds started with size sorting, the grid view and system titles hidden.

A controller recording repeatedly requested a sort change with Y. The measurement ran from the start of the emulator process to the first write to the settings file. It includes emulator startup and input timing. It measures when the app first accepts a command, while off-screen icons and any newly requested alphabetical sorting can finish later.

| Version | Trial 1 | Trial 2 | Trial 3 | Median | AM title detail calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1.0.0 | 15.563 s | 15.432 s | 15.458 s | 15.458 s | 181 |
| 2.0.0 | 2.387 s | 2.385 s | 2.351 s | 2.385 s | 3 |

The time difference is specific to this profile, computer and test library. A real SD card, a different catalog or a different sort order can change the result. The application still enumerates and checks the IDs of both media. It queries visible records in blocks of up to 32 per medium. If a grouped query fails, Octet retries the records individually. An unreadable record is locked.

The in-memory test with 300 user entries plus 100 hidden entries needs 10 grouped calls. With all 400 shown, deleting one title requires one live check, a fresh enumeration, 14 grouped requests for the remaining 399 entries and no new reads of unchanged metadata.

## Native tests

Run `make tests`. The C++ service double makes no calls to a console. Thirteen suites cover the following behaviors.

- All 65,536 category values on both stores, active programs, related IDs, media mismatches and invalid records.
- French and English names, UTF-16, number formatting, six color pairs, preference migration and malformed files.
- SMDH pixels, DS icon tiles and DSi banner sequences. Tests cover palette changes, both flips, time wrap, all 64 steps, truncated buffers, static fallback and skipping off-screen updates.
- 15,000 navigation steps, page selection, independent tabs, sorted views, group failures, stale metadata and loading a page before the background reads finish.
- Release before confirmation, wrong chords, interrupted holds, touch input, sleep, cancellation and stopping between entries.
- Host changes, target replacement, version, type or size changes, unknown identity, service errors, missing media and a supposedly deleted title still in the new inventory.

The test banner from [banner.hpp](../tests/banner.hpp) is a new indexed 32×32 sprite. [The animated preview](dsi-animation.png) captures 12 steps through the same metadata decoder, clock and framebuffer renderer as the console application. No test assets are linked into the release executables.

## Emulator observations from 2.0.0

| Scenario | Observed result |
| --- | --- |
| 3DSX | Launch and catalog reads succeeded. When Azahar gave no usable host ID, the app was read-only. |
| 3DS / CCI | The image loaded with program ID `000400000EC76100`. Button input changed the language to French and the palette to Mango. |
| Installed CIA | Octet reopened with the saved settings and its current title locked. The two selected test applications disappeared from the virtual SD card. The running title and unselected third application kept the same SHA-256 values. |
| System-title test | The virtual NAND contained an extra copy of a test application under the synthetic system ID `000400100EC77800`. Holding A + X on the warning did nothing. Holding L + R + X for five seconds removed the single synthetic entry. Both TWL test entries remained. |
| TWL entries | User and system entries reached the correct tab. This Azahar build reported unimplemented legacy banner and TWL quota calls, so fallback names and “Space unknown” were used. |
| Recording | Some Azahar video dumps failed to finalize after APT closed the application. File checks and AM logs were used in addition to the captured frames. Launch and settings tests also ran with recording disabled. |

| Simulated system warning | Result after the request |
| --- | --- |
| ![Azahar running Octet with a simulated system title](azahar-systeme.png) | ![Only the targeted synthetic entry was removed](azahar-systeme-bilan.png) |

[Two user titles removed in the batch test](azahar-bilan.png).

## Deletion boundaries

| Medium | Category | Path |
| --- | --- | --- |
| SD | `00040000`, `00040002`, `0004000E`, `0004008C` | User application, demo, update, DLC |
| NAND | `00048004` | User DSiWare |
| NAND | `00040010`, `0004001B`, `00040030`, `0004009B`, `000400DB`, `00040130`, `00040138`, `00048005`, `0004800F` | Single system title with a separate confirmation |

These [3DS and TWL categories](https://3dbrew.org/wiki/Title_list) include critical firmware, modules, applets and data. A recognized category does not make deletion safe. System entries never join user batches. The application uses [libctru AM](https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/am.h) to request removal. The user path calls `AM_DeleteUserTitle`. A user error never triggers a retry through `AM_DeleteTitle`, which is restricted to the separate system path.

For both paths, the ID, medium, size, version, title type and active program are checked again before each request. Failed checks stop the operation. Only a fresh inventory can confirm that a title is absent.

| Local error | Meaning |
| --- | --- |
| `0x0C7E0001` | Incomplete inventory, duplicate IDs or more than 2,048 titles on one medium |
| `0x0C7E0002` | Different title information since selection |
| `0x0C7E0003` | Protected target or changed host |
| `0x0C7E0004` | Host identity unavailable |
| `0x0C7E0005` | Inconsistent title ID or size |
| `0x0C7E0006` | SD card absent |

Other errors come from console services. Record the displayed ID and code before closing the report.

## Packaging

The Windows build used devkitARM r68, libctru 2.7.0, makerom 0.19.0 and bannertool 1.2.3. Run `python3 tools/package.py --verify` from the repository root to verify the 3DSX metadata, matching CIA and CCI program partitions, ExeFS contents, title ID and version, service declarations, SD file layout and SHA-256 checksums. The check compares both CWAV channels in the HOME banner against the original 1.3-second, 32 kHz stereo WAV in `assets/`. Playback on a physical HOME Menu has not been tested.

The implementation uses the [console language service](https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/cfgu.h), [FS legacy banner API](https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/fs.h), [DSi banner layout](https://fileformats.org/code/firmware/nds/banner/) and [GBATEK animation token specification](https://fabiensanglard.net/another_world_polygons_GBA/gbatech.html).
