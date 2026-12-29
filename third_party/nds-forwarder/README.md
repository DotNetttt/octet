# DS components in Octet 2.2.0

Octet uses the SD template distributed by MechanicalDragon0687 and the offline files distributed by RocketRobz. These are unmodified homebrew components. The paths in this document refer to [Octet’s source tree](https://github.com/DotNetttt/octet/tree/v2.2.0/third_party/nds-forwarder). The SD download also includes this notice and the two license texts.

## DSiWare launcher

[MechanicalDragon0687’s NDSForwarder](https://github.com/MechanicalDragon0687/NDSForwarder) supplies the [template and layout](https://github.com/MechanicalDragon0687/ndsForwarder/tree/ad56edf6202dd49497d65e7275c76c5c7e11c536/romfs/templates). Thanks to Olmectron for the original template distribution. Octet keeps `sdcard.nds` and `sdcard.fwd` together under `template/`. Only the SD template is used.

The [upstream template update](https://github.com/MechanicalDragon0687/ndsForwarder/commit/174db603288309a27dab2b423f79f0f2cd04536f) identifies [NTR Forwarder SD-5](https://github.com/RocketRobz/NTR_Forwarder/tree/2bd3a28151d51217bd84f33007d6c0f5daf8bb2c/SD%20Card/twlnand) as the launcher version. Octet fills a copy in memory with the selected path, game code, names, icon, animation and updated checksums.

- [NDSForwarder source archive](https://github.com/MechanicalDragon0687/ndsForwarder/archive/ad56edf6202dd49497d65e7275c76c5c7e11c536.zip) · [GPL v3](GPL-3.0.txt)
- [NTR Forwarder SD-5 source archive](https://github.com/RocketRobz/NTR_Forwarder/archive/2bd3a28151d51217bd84f33007d6c0f5daf8bb2c.zip) · [GPL v2](GPL-2.0.txt)

## SD files

[Open the SD-30 release](https://github.com/RocketRobz/NTR_Forwarder/releases/tag/SD-30) for the original download. Its six files under `_nds/` are included here under `romfs/_nds/`.

| File | Project and source |
| --- | --- |
| `ntr-forwarder/sdcard.nds`, `ntr_forwarder.ini` | [RocketRobz’s NTR Forwarder SD-30](https://github.com/RocketRobz/NTR_Forwarder/tree/7f69da9f6953313af3a316d891bca455aa6fb1bd/SD_Card/sd) · [Source archive](https://github.com/RocketRobz/NTR_Forwarder/archive/7f69da9f6953313af3a316d891bca455aa6fb1bd.zip) · [GPL v2](GPL-2.0.txt) |
| `nds-bootstrap-release.nds`, `nds-bootstrap-hb-release.nds`, `nds-bootstrap.ini`, `release-bootstrap.ver` | [DS-Homebrew’s nds-bootstrap v2.17.0](https://github.com/DS-Homebrew/nds-bootstrap/releases/tag/v2.17.0) · [Source archive](https://github.com/DS-Homebrew/nds-bootstrap/archive/b9044ff2e66d5a522f9678c185f421a603f97d7a.zip) · [GPL v3](GPL-3.0.txt) |

The two configuration files come from the SD-30 pack. Octet skips files that already exist. It supplies the version marker only when installing both nds-bootstrap programs together.

## Integrity

The SD-30 archive has SHA-256 `1d35fcfc2c5d5105089c90c44ebcaf7fb80aa79576dbe7ee374c541d85da529e`. The repository includes individual digests in [SHA256SUMS.txt](https://github.com/DotNetttt/octet/blob/v2.2.0/third_party/nds-forwarder/SHA256SUMS.txt). Run `python3 tools/package.py --verify` from the Octet project root to verify the released files.
