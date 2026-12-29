# Changelog

## 2.2.0

- Install new NDS shortcuts directly as DSiWare from **Settings → Create NDS forwarder**. Confirm with **A** or the touch screen. The CIA export option and YANBF requirement are gone. Shortcuts created with 2.1.0 stay unchanged.
- Set up missing DS launch files offline on first use. Check available space and keep existing files, configuration, games and saves intact.
- Keep localized titles and animated DSi banners where available. Check the selected file and installed IDs again before installation.
- Use the SD template from [NDSForwarder](https://github.com/MechanicalDragon0687/NDSForwarder) and bundle [NTR Forwarder](https://github.com/RocketRobz/NTR_Forwarder) with [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap). See [versions and sources](third_party/nds-forwarder/README.md).

## 2.1.0

- Add **Settings → Create NDS forwarder**. Browse the SD card, review the name and icon of a DS file, then export a CIA or install a 3DS shortcut directly. Playback uses the [YANBF forwarder pack](https://db.universal-team.net/3ds/yanbf). The workflow was inspired by [NDSForwarder](https://github.com/MechanicalDragon0687/ndsForwarder).
- Render the Octet logo as three beveled 3D plates on the HOME Menu. Keep the original stereo jingle.
- Start browsing after the focused title loads when sorting by size. Prioritize visible icons while navigating. Name sorting waits only for the current tab.
- Avoid overwriting installed IDs and exported CIAs. Recheck the file and title inventory before writing a shortcut.

## 2.0.1

- Match both screen backgrounds, menu bars, lists, settings and dialogs to the selected fruit palette. Each tab has its own shade. Red system warnings keep their color.
- Improve text contrast on disabled controls and category labels. Test the colors of all twelve palette and tab combinations.
- Show real Nintendo 3DS and DSiWare menu icons in both README galleries. Keep test captures separate from the documentation images.

## 2.0.0

- Mark system titles with a red warning triangle. Recognized system categories on internal storage now have a separate, single-title removal screen. A five-second **L + R + X** hold is required. **Deleting system software can prevent the console from booting.**
- Keep all system titles out of batches, even when the user selects an entire page. Recheck the running title and exact target before each operation.
- Follow the console language by default. Switch between French and English without rescanning the SD card. Preserve compatible 1.0 display preferences.
- Add Melon, Kiwi, Mango, Blueberry, Grape and Pitaya accent colors.
- Query title details in groups, skip hidden metadata and load the visible page first when sorting by size. Reuse unchanged icons after deletion.
- Play native DSi banner sequences on the visible page. Fall back to the static icon or title code when needed.
- Replace touch navigation arrows with a swipe across the title details. Keep **START Quit** as the only persistent library footer hint.
- Add a 1.3-second stereo HOME Menu jingle, a CCI cartridge image, bilingual guides and host-side release checks.

## 1.0.0

- First French-language release with Nintendo 3DS and DSiWare tabs, grid and list views, size and name sorting, per-tab user-title batches and read-only system entries.
