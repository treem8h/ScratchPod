# ScratchPod

![ScratchPod: custom firmware for the Fosi DAP Neo](docs/screenshots/hero.png)

**Custom firmware for the Fosi Audio DAP Neo, with a turntable Scratch mode,
a classic click-wheel player style interface and eleven original games,
in English and Italian.**

ScratchPod is based on [NeoPod](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware)
by danielNZ27, itself a port of [EchoPod](https://github.com/BasilSkyWalk/echopod)
by BasilSkyWalk. Free software under the GNU GPL v3 or later.

[Italiano: README.it.md](README.it.md)

> [!CAUTION]
> **Use at your own risk.** Installing custom firmware can leave the player
> unable to start until it is recovered from a computer, and can lose the data
> on the card. Read [Safety, recovery and rollback](#safety-recovery-and-rollback)
> before you start. ScratchPod is an independent hobby project, **not affiliated
> with, endorsed or supported by Fosi Audio or Apple**.

| Home | Now Playing | Cover Flow |
| :---: | :---: | :---: |
| ![Home menu](docs/screenshots/home.png) | ![Now Playing](docs/screenshots/now-playing.png) | ![Cover Flow](docs/screenshots/cover-flow.gif) |

| Scratch | Lyrics | Rating |
| :---: | :---: | :---: |
| ![Scratch mode](docs/screenshots/scratch.gif) | ![Lyrics](docs/screenshots/lyrics.png) | ![Rating a song](docs/screenshots/rating.png) |

| Extras | Search | EQ |
| :---: | :---: | :---: |
| ![Extras menu](docs/screenshots/extras.png) | ![Search](docs/screenshots/search.png) | ![EQ presets](docs/screenshots/eq.png) |

| Settings | About | Language (first start) |
| :---: | :---: | :---: |
| ![Settings](docs/screenshots/settings.png) | ![About](docs/screenshots/about.png) | ![Language choice](docs/screenshots/language.png) |

| Notices | Bluetooth | USB |
| :---: | :---: | :---: |
| ![Centred notice](docs/screenshots/hud.png) | ![Bluetooth connected](docs/screenshots/bluetooth-hud.png) | ![USB connected](docs/screenshots/usb.png) |

---

## Highlights

- **Scratch mode.** The click wheel becomes a turntable: scratch a sample by
  hand, over your music or on its own. VOL+ is the cut, VOL− the cue, OK
  starts and stops the motor. Five samples are included; drop your own WAV
  files in `/.echo/scratch/`, and fine-tune the feel in `/.echo/scratch.txt`.
- **Classic click-wheel player style.** Glossy title bar, Now Playing with a
  tilted cover and reflection, the volume bar on the volume keys (turn the
  wheel while it shows to keep adjusting), centred
  notices and USB / USB DAC / charging screens.
- **Cover Flow**, **lyrics** (FLAC `LYRICS` tags; timed lines follow the song),
  **song ratings** (0–5 stars), **Music › Search** with a letter wheel,
  **Audiobooks** and **Podcasts** shelves that remember your place, the
  classic **EQ preset list**, **Volume Limit**, **Gapless** on/off and a
  **wheel lock** so the player does not wake in your pocket.
- **English and Italian.** Switch any time in Settings › Language; the player
  asks on the first start. The Italian text is `/.echo/lingua-it.bin` (without
  it the player stays in English), and the games follow the same choice.
- **Back to Now Playing:** while music plays, an untouched menu returns to Now
  Playing after 10 s (Settings › Display & Controls: Off / 5 / 10 / 30 s).
- **Power key:** tap = back (screen off at the home menu), hold 1 s = lock at
  once with the music still playing, hold 3 s = switch off.
- **Settings › About:** songs, artists, albums, hours of music and version.
- **Extras:** Games, Sleep Timer and Stopwatch.
- **11 original games** on the card, plus Music Quiz built in.
- **Battery work:** both cores sleep between ticks, the panel sleeps with the
  screen off and refreshes more slowly when still, the audio output powers
  down after a 15 s pause, the screen dims before it turns off, and Bluetooth
  connects only when you choose and turns itself off when unused.
- Everything NeoPod already does: FLAC up to 24-bit/192 kHz, MP3, AAC-LC,
  Opus and WAV, gapless playback, ReplayGain, Bluetooth headphones with saved
  devices, USB storage and USB DAC modes.

### New in 1.1

- **Favorites are your rated songs:** Music › Favorites lists **Shuffle**
  (every song with at least one star, shuffled, straight to Now Playing; it
  turns Settings › Playback › Shuffle to Songs, which stays on) and one row
  per rating from ★★★★★ to ★, each with its number of songs. A star row
  opens the songs with exactly that rating, in library order (album title,
  album artist, then disc and track); OK plays the list from that song, with
  Shuffle and Repeat as set. Rate a song in Now Playing (OK, turn to the
  stars, OK) and it is in the list right away; up to 1,024 rated songs
  ("Favorites is full" after that). The old favorite albums (which could not
  be added on the Neo) are gone; an existing `favorites.bin` stays on the
  card, and new cards no longer get one.
- **Play Next and Up Next:** hold OK on a song in any list for **Play Next**
  / **Add to Up Next**; Music › **Up Next** (shown while songs are queued)
  lists the queue, which is kept when you switch off.
- **Shuffle Songs** at the end of Music plays the whole library shuffled
  (it turns Shuffle on, like the iPod).
- **Now Playing:** a quick **double OK** shows the controls row (rating,
  lyrics, shuffle…) without pausing; a single tap still plays/pauses and
  shows them. Turning the wheel fast seeks 15 s per step instead of 5 s.
- **Stopwatch:** Start/Pause and Lap/Reset buttons, tenths of a second, and
  it keeps running while you use other screens.
- **Screen off:** with Side buttons on Volume, holding VOL+ / VOL− for a
  second skips to the next / previous song; a tap still changes the volume.
- **USB DAC:** hold Power or OK for a second to leave DAC mode (before, only
  unplugging worked); the computer lists the player as **ScratchPod**.
- **Smaller things:** Search, Custom EQ, Music Quiz and Stopwatch take fast
  OK taps as taps (no more accidental Back); a Power tap right after a Back
  to the home menu no longer turns the screen off; Rescan library asks
  first; About counts what the Music lists show; Settings › Audio › Output
  (no effect on the Neo) is gone and Side buttons read Volume / Tracks /
  Both; Quiz Italia and Parole in Giro appear only with the menu in Italian;
  the no-card message says to insert a card.
- **Removed: Alarm and Clock.** The Neo has no clock that survives switching
  off, so a set alarm could silently never ring. Saved alarm settings are
  kept in the file and ignored.
- **Bluetooth headphone keys:** play/pause on the headphones always toggles
  the player (one tap plays or pauses), next/previous work like the player
  keys (except in Music Quiz, where they are ignored), and each volume click
  moves 3 of the 50 steps and shows the volume bar. A pause from the
  headphones stops the Bluetooth stream at once.
- **Wheel volume:** while the volume bar shows, the wheel changes the volume
  one step at a time.
- **Lyrics:** Back from the Lyrics page no longer freezes the player, and the
  text jumps to each new line instead of scrolling.
- **Long sessions:** USB Storage sessions, rescans and music checks no longer
  use up the player's eight open-file slots (after a few of them, tracks
  could fail to open). The music check after USB Storage looks 15 folder
  levels deep; music added deeper shows up after Settings > Rescan library.
- With the screen off, Scratch and the games no longer take the keys; the
  first-start language question stays until a language is chosen; the wheel
  clicker is gone. Opt-in Bluetooth log for bug reports (see Safety).
  Full list: [CHANGELOG.md](CHANGELOG.md).

### Games

| Groove Chain | Vinyl Dash | Minigolf DJ |
| :---: | :---: | :---: |
| ![Groove Chain](docs/screenshots/groove-chain.gif) | ![Vinyl Dash](docs/screenshots/vinyl-dash.gif) | ![Minigolf DJ](docs/screenshots/minigolf.gif) |

| Crate Drop | Crate Breaker | Note Runner |
| :---: | :---: | :---: |
| ![Crate Drop](docs/screenshots/crate-drop.png) | ![Crate Breaker](docs/screenshots/crate-breaker.png) | ![Note Runner](docs/screenshots/note-runner.png) |

| Bass Defense | Cable Snake | Solitario |
| :---: | :---: | :---: |
| ![Bass Defense](docs/screenshots/bass-defense.png) | ![Cable Snake](docs/screenshots/cable-snake.png) | ![Solitario](docs/screenshots/solitario.png) |

| Games menu | Quiz Italia | Parole in Giro |
| :---: | :---: | :---: |
| ![Games menu](docs/screenshots/games.png) | ![Quiz Italia](docs/screenshots/quiz.png) | ![Parole in Giro](docs/screenshots/parole.png) |

Groove Chain (vinyl chain shooter), Bass Defense (fixed shooter), Cable Snake,
Crate Breaker (brick breaker), Crate Drop (falling crates), Minigolf DJ (nine
holes), Note Runner (maze chase), Parole in Giro (Italian word game), Quiz
Italia (600 Italian questions), Solitario (Klondike) and Vinyl Dash (speed
platformer). All game code, levels and art are original; the art is drawn by
scripts in this repository. Games live on the card in `/.echo/games/` and
never touch the firmware; see [docs/game-sdk.md](docs/game-sdk.md) to write
your own.

---

## Supported device

**Fosi Audio DAP Neo only** (USB ID `071b:3203`, internal drive "DAP Sys").
The image is built for the Neo's display, buttons and audio path and must not
be installed on any other player. For the FiiO Echo Mini / Snowsky, use
EchoPod.

You need a microSD card (FAT32 or exFAT) for the music and for the `/.echo`
folder, which holds the decoders, the Scratch module, the games and your
settings. **The `/.echo` folder must always be on the card**: without it the
player has no decoders.

## What is in the release package

```
ScratchPod-1.1/
  DP3_V210.IMG            the firmware
  SHA256SUMS.txt          checksums the flasher verifies (image + card files)
  SHA256SUMS-FULL.txt     checksums of every file in the package
  sd-card/.echo/          everything that goes on the microSD card:
    neo_scan.bin, neo_flac.bin, neo_mp3.bin, neo_aac.bin, neo_opus.bin,
    boot.rgb565           (the six files the flasher copies by itself)
    neo_scratch.bin       the Scratch module
    lingua-it.bin         the Italian language
    scratch/              the five Scratch samples
    scratch.txt           Scratch tuning (optional)
    games/                eleven games (<id>.bin) and their data folders
  flash-neo.exe           Windows flasher (graphical, no Python needed)
  flash-neo.py            flasher, command line (Windows and macOS)
  flash_neo_gui.py        the graphical flasher's source
  FLASHER-SHA256SUMS.txt
  flasher-exe-source/     the exact sources flash-neo.exe was built from
  README.md, README.it.md, INSTALL.txt, INSTALL.it.txt, CHANGELOG.md
  LICENSE, NOTICE, THIRD-PARTY-NOTICES.md, CREDITS.md, licenses/
```

`neo_scratch.bin` and the games are tied to the firmware build: always copy
them from the same package as the image, or Scratch says "Copy Neo support
files to the SD card" and the games say "Game is from another build".

---

## Install

Charge the player first, use a cable straight into the computer (no hub), and
**back up the card's `/.echo` folder** before you start.

Check the download (macOS/Linux: `shasum -a 256 -c SHA256SUMS-FULL.txt`;
Windows: `certutil -hashfile DP3_V210.IMG SHA256`, or `Get-FileHash
DP3_V210.IMG` in PowerShell, and compare with `SHA256SUMS.txt`).

### A. First install, from Fosi's stock firmware

1. Connect the player and turn it on. Copy the **whole** `sd-card/.echo`
   folder to the root of the microSD card (you get `<card>/.echo/neo_scan.bin`,
   `<card>/.echo/games/…` and so on). On a Mac, run `dot_clean -m` on the
   card's `.echo` folder afterwards.
2. Copy `DP3_V210.IMG` to the root of the player's internal drive ("DAP Sys").
3. Eject both drives. The stock bootloader finds the image and installs it.
   If nothing happens, restart the player with it switched on, or start the
   stock firmware's system update. If it does not reboot by itself after the
   update, press the reset pinhole next to the USB-C port once.
4. The home menu now shows **Scratch**, and Extras › Games lists the eleven
   games.

### B. Update from NeoPod or an earlier ScratchPod (recovery mode)

**1. Prepare the card** (player on, connected in USB Storage mode):

- Copy `sd-card/.echo/neo_scratch.bin`, `sd-card/.echo/lingua-it.bin` and the
  whole `sd-card/.echo/games` folder into the card's `/.echo/`. Copy
  `scratch/` and `scratch.txt` too if the card does not have them yet.
- **Merge the `games` folder, never replace it:** Replace deletes the game
  saves (`games/<id>/save.bin`). Windows Explorer merges by itself. On a Mac,
  run in Terminal from the package folder
  `ditto sd-card/.echo/games "/Volumes/<CARD>/.echo/games"`, or hold Option
  while dragging in the Finder and choose **Merge** (if the Finder offers
  only Replace, click Stop and use `ditto`).
- Move the card's old `/.echo/neo_scan.bin` off the card (into your backup).
  On the first start the new firmware may rescan the library before the
  flasher has copied the matching scanner; without the old file it just waits
  ("Copy Neo support files to the SD card").
- Mac: `dot_clean -m "/Volumes/<CARD>/.echo"`. Eject both drives.

**2. Enter recovery mode.** Unplug the cable and switch the player off (hold
Power). Hold **VOL+, VOL− and OK** together (not Power), and while holding
them plug in the cable. Release after 3–5 seconds. The screen stays black:
that is correct.

**3. Flash.**

- **Windows:** open `flash-neo.exe`, choose `DP3_V210.IMG`, and follow the
  three pages. It checks the package, writes both firmware slots, restarts the
  player and copies the six companion files to the card.
- **macOS:** install libusb once (`brew install libusb`), then from the
  package folder:

  ```
  python3 flash-neo.py "$PWD/DP3_V210.IMG" --sd-drive "/Volumes/<CARD>"
  ```

  On Windows with Python 3 instead of the app (no libusb needed), from the
  package folder, with your card's drive letter:
  `python flash-neo.py DP3_V210.IMG --sd-drive F:\`

  Never unplug during "Writing". Expected output: `Validated firmware and 6
  matching SD companion files`, two `Writing … 100%` lines, `Verified Slot 1`,
  `Trying normal reset`.

**4. If the screen stays black after the reset**, the firmware is already
written: unplug, press the reset pinhole once, wait a few seconds and press
Power. Then reconnect in USB Storage mode and finish the companion files:

```
python3 flash-neo.py "$PWD/DP3_V210.IMG" --sync-only --sd-drive "/Volumes/<CARD>"
```

(Windows: **Finish SD companions only** in the app, or
`python flash-neo.py DP3_V210.IMG --sync-only --sd-drive F:\`). Finally compare
`/.echo/neo_scratch.bin` and `/.echo/games` on the card with the package and
eject.

Settings, library, ratings and saved Bluetooth devices are kept. More flasher
options: [docs/flash-neopod.md](docs/flash-neopod.md).

### The `/.echo` folder on the card

```
/.echo/
  neo_scan.bin  neo_flac.bin  neo_mp3.bin  neo_aac.bin  neo_opus.bin
  boot.rgb565          boot image (all black: no logo, no text)
  neo_scratch.bin      Scratch module
  lingua-it.bin        Italian language (optional: without it, English only)
  scratch.txt          Scratch tuning (optional)
  scratch/*.wav        Scratch samples, played in name order
  games/<id>.bin       one file per game
  games/<id>/          the game's data and saves
  settings, library, covers, ratings, bookmarks…   written by the player
```

Put music anywhere else on the card; audiobooks in `/Audiobooks/<book>/` and
podcasts in `/Podcasts/<show>/`.

---

## Using it

| Control | In menus | On Now Playing |
| :--- | :--- | :--- |
| Wheel | scroll | preview a position (OK jumps there; turn fast for 15 s steps) |
| OK | select; double-press = back (Search, Custom EQ, Music Quiz and Stopwatch: every press counts) | tap = play / pause and show the controls row (rating, lyrics, …); double-press = show the controls without pausing |
| OK held 1 s | play / pause; on a song in a list: Play Next / Add to Up Next | play / pause |
| VOL+ / VOL− | volume (Settings › Display & Controls › Side buttons) | volume |
| VOL+ and VOL− together | open Scratch | open Scratch |
| Power | back; at the home menu, screen off; hold 1 s = lock; hold 3 s = switch off | same |

With the screen off: OK pauses/resumes, double OK skips, VOL+ / VOL− held
1 s skip to the next / previous song (a tap changes the volume); the wheel
lock (Settings, default 40 steps) protects against waking in a pocket.

**Scratch:** wheel = scratch, OK = motor on/off, OK twice = next sample, OK
held + wheel = Scratch volume, VOL+ = cut (held = mute), VOL− = cue (held
1 s = leave), Power = leave.

Every key, menu and setting is explained in the user guide:
[docs/user-guide.md](docs/user-guide.md) (Italiano:
[docs/user-guide.it.md](docs/user-guide.it.md)).

---

## Safety, recovery and rollback

- **Recovery mode cannot be erased.** VOL+ + VOL− + OK while plugging the
  cable starts the chip's own USB loader (maskrom/Rockusb), which lives in ROM.
  If the player is stuck: unplug, press the reset pinhole (not Power), then
  enter recovery straight into the computer and flash again.
- **Black screen after flashing:** unplug, reset pinhole, wait, Power
  (install step 4). Do not flash again.
- **Back to ScratchPod 1.0:** first move `/.echo/neo_scan.bin` off the card.
  1.0 does not check which build a `neo_scan.bin` comes from, and 1.1's file
  can crash a library scan under 1.0 (the same applies if a 1.1 flash did
  not take after you copied the 1.1 files). Flash 1.0's `DP3_V200.IMG` with
  the flasher from the 1.0 package as in install B; it copies 1.0's
  `neo_scan.bin` and the other companions (`--sync-only` after a black
  screen). Then copy 1.0's `neo_scratch.bin` and merge its `games` folder, so
  the image, `neo_scan.bin`, `neo_scratch.bin` and the games all come from
  1.0. Settings, library, ratings and game saves are kept (if 1.1 was playing
  a star list, 1.0 starts without resuming it).
- **Back to NeoPod:** download the NeoPod v1.8.2 package from the
  [NeoPod repository](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware)
  and flash its `DP3_V182.IMG` the same way, with its own `sd-card/.echo`.
  NeoPod ignores ScratchPod's extra files; it may not recognise
  ScratchPod's saved settings (keep your `/.echo` backup).
- **Back to Fosi's stock firmware:** use danielNZ27's
  [firmware restore tool](https://github.com/danielNZ27/Fosi-Dap-Neo-firmware-restore-tool)
  (Windows), or the flasher's **Firmware only** mode with the stock image.
- **Card problems:** the card can always be read in a card reader; the files
  in `/.echo` can be copied by hand. Keep your backup of `/.echo`.
- Logs for bug reports: create an empty `/.echo/bt-log.on` and the player
  records what the Bluetooth module says in `/.echo/bt-log2.txt` (16 KB,
  started again at every power-on). A battery log is off unless you create
  an empty `/.echo/battery-log.on`. Without these files nothing is logged.

No warranty: see sections 15–16 of the [licence](LICENSE).

---

## Building from source

Requirements: macOS (Apple silicon or Intel; the scripts call
`/usr/bin/python3`, which needs Pillow), CMake ≥ 3.25, Ninja, Python 3, and
**Arm GNU Toolchain 15.2.Rel1**
(`arm-none-eabi-gcc`). Other compiler versions work, but only 15.2.Rel1
reproduces the released image byte for byte.

```
ARM_TOOLCHAIN=/path/to/arm-gnu-toolchain-15.2.rel1-…-arm-none-eabi \
NEO_BUILD=build/neo \
    tools/build-neopod-macos.sh 210
```

This builds the firmware, the core-1 decoders, the Scratch module and the
eleven games, and writes `build/neo/pkg/DP3_V210.IMG` with
`build/neo/pkg/sd-card/.echo/` and `SHA256SUMS.txt`. `GAMES_HOST_BUILD` and
`TMPDIR` can point elsewhere (an external disk, for example). Host tests and
the desktop simulator: `cmake --preset dev && cmake --build --preset dev &&
ctest --preset dev` (see [docs/architecture.md](docs/architecture.md)); with
`ARM_TOOLCHAIN` set as above, ctest also builds the Neo release targets and
runs the RAM and heap audit. One check, `no_comments`, still fails: the
flasher and some games keep their comments.
`build-neopod.ps1` is NeoPod's Windows script and does not build the Scratch
module or the games.

The firmware's code region is almost full (2,760 bytes free under the
171,028-byte limit in 1.1) and the link fails if data RAM would pass `0x0304A000` or
high RAM `0x0308D000`: remove something before adding something.

---

## Credits

ScratchPod is based on **NeoPod** by danielNZ27, itself a port of **EchoPod**
by BasilSkyWalk; EchoPod builds on ReChord's hardware research and on
EchoPod Enhanced by qurolates. Modified by treem8h, 2026. Third-party code and
data: libmad, libopus, the Helix AAC decoder, the Inter font and the
paroleitaliane word list. Full list: [CREDITS.md](CREDITS.md) and
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Changes:
[CHANGELOG.md](CHANGELOG.md).

Parts of this project were written with the help of AI tools.

## Licence

GNU General Public License v3.0 or later ([LICENSE](LICENSE), [NOTICE](NOTICE)).
Third-party components keep their own licences.

Fosi Audio and DAP Neo are trademarks of Fosi Audio. Apple and iPod are
trademarks of Apple Inc. FiiO and Snowsky are trademarks of their owners.
ScratchPod is not affiliated with, endorsed or sponsored by any of them;
"classic click-wheel player style" describes the look only.
