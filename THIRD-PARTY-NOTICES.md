# Third-party notices

ScratchPod as a whole is licensed under GPL-3.0-or-later (`LICENSE`). The
components below are included in this repository or in the release package
and keep their own licences and copyright notices. Licence texts are in the
files named in each row; `licenses/` holds copies for the release package.

## Firmware and SD-card modules

| Component | Used for | Licence | Where |
| --- | --- | --- | --- |
| [EchoPod](https://github.com/BasilSkyWalk/echopod) by BasilSkyWalk and contributors | the original firmware this work derives from | GPL-3.0-or-later | `LICENSE` |
| [NeoPod](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware) by danielNZ27 | the Fosi DAP Neo port this work derives from | GPL-3.0 | `LICENSE`, `licenses/NeoPod-LICENSE.txt` |
| [EchoPod Enhanced](https://github.com/qurolates/echopod-enchanced) by qurolates | AAC/Opus integration and audio-settings work adapted by NeoPod | GPL-3.0 | `LICENSE` |
| [libmad](https://codeberg.org/tenacityteam/libmad) 0.16.4, Underbit Technologies and the Tenacity team | MP3 decoding (`neo_mp3.bin`) | GPL-2.0-or-later | `third_party/libmad/COPYING`, `COPYRIGHT` |
| [libopus](https://opus-codec.org/) 1.5.2, Xiph.Org Foundation and contributors | Opus decoding (`neo_opus.bin`) | BSD-3-Clause | `third_party/libopus/COPYING`, `licenses/Opus-COPYING.txt` |
| Helix DNA AAC decoder, RealNetworks, Jon Recker, Ken Cooke | AAC-LC decoding (`neo_aac.bin`, a separate core-1 module on the card) | RealNetworks Public Source License 1.0 / Community Source License | `third_party/helix_aac/RPSL.txt`, `RCSL.txt`, `licenses/Helix-*.txt` |
| [Inter](https://github.com/rsms/inter) by The Inter Project Authors | the UI and game font, pre-rendered into `src/fonts` | SIL Open Font License 1.1 | `assets/fonts/inter/OFL.txt` |
| [paroleitaliane](https://github.com/napolux/paroleitaliane) by Francesco Napoletano (napolux), commit `2951524` | the Italian word list of *Parole in Giro* (`/.echo/games/parole/parole.bin`, `seeds.bin`) | MIT | `src/games/parole/NOTICE` (also shipped as `/.echo/games/parole/NOTICE.txt`) |

FLAC and WAV decoding on the player are EchoPod's own code.

## Host tools and simulator only (not in the firmware)

| Component | Used for | Licence | Where |
| --- | --- | --- | --- |
| [dr_libs](https://github.com/mackron/dr_libs) by David Reid | FLAC/MP3/WAV decoding in the desktop simulator | Public domain (Unlicense) or MIT-0 | `third_party/dr_libs/LICENSE` |
| [rkdeveloptool](https://github.com/rockchip-linux/rkdeveloptool) by Rockchip | maskrom recovery (not included; `tools/patch_rkdeveloptool.py` patches a checkout) | GPL-2.0 | upstream |
| [mutagen](https://github.com/quodlibet/mutagen), Pillow, pyusb and the other Python packages in `tools/requirements*.txt` | library indexer, image tools, flasher | their own licences | installed by pip, not included |

## Windows flasher (`flash-neo.exe`, unchanged from NeoPod v1.8.2)

The EXE bundles PySide6 / Shiboken6 / Qt 6.10.2 (LGPL-3.0, `licenses/LGPL-3.0.txt`),
the Python runtime (PSF licence, `licenses/Python-LICENSE.txt`) and the
PyInstaller bootloader (GPL-2.0-or-later with the bootloader exception).
Details and source links: `licenses/FLASHER-THIRD-PARTY.txt`.

## ScratchPod's own content

- **Games**: the eleven games in `src/games/` and Groove Chain (`src/game/`),
  their code, levels, pixel art (drawn procedurally by the scripts in the
  repository; no external images) and the questions of *Quiz Italia*
  (`src/games/quiz/domande.json`) are original work of this project, under
  GPL-3.0-or-later like the rest of the code.
- **Scratch samples**: the five short WAV samples in `assets/scratch/`
  (copied to `/.echo/scratch/`) are distributed with ScratchPod with the
  rights holder's permission and may be freely redistributed with it; see
  `assets/scratch/NOTICE.txt`.

## USB IDs

The USB vendor ID `1209` comes from [pid.codes](https://pid.codes).
