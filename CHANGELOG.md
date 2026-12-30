# Changelog

## ScratchPod 1.1 — 2026-12-30

Firmware image: `DP3_V210.IMG`. The firmware identifies itself as `ScratchPod 1.1`.

**Bluetooth headphone controls**
- The Bluetooth module reports the headphones' keys as two-byte lines that the
  firmware used to drop: `CC` play, `CP` pause, `CB` next, `CA` previous, `CU`/`CD`
  volume up/down (letters from stock V137's mod81 parser; stock ignores CU/CD).
  Play and pause both toggle the player, so one tap always plays or pauses:
  AirPods guess the player's state and sent pause for the first tap after
  connecting to a paused player, which did nothing (a second toggle within
  0.4 s is ignored). Next/previous follow the player keys (previous restarts a
  track after 3 s); each volume click moves 3 of the 50 volume steps and shows
  the volume bar. Keys count only from the connected, approved device.
- A pause from the headphones stops the Bluetooth stream at once (what a pause
  on the player does after 15 s). Resuming then restarts the track at the paused
  position, a moment slower. A pause from the player keeps the 15 s silent
  stream; in Scratch and the games nothing changes.
- Opt-in log for the test: create `/.echo/bt-log.on` (checked once per
  power-on as the player starts, without using a file slot); every line the
  module sends except the `CQ` status polls is appended raw to
  `/.echo/bt-log2.txt` (16 KB, created and zeroed at each power-on, with `BOOT`
  written at once at the start). 512-byte pages are written a second after the
  last line (10 s at the latest), when a page fills, right before USB Storage
  and before turning off, through Bluetooth restarts and USB sessions, until
  full; a failed write is retried. The old 768-byte `bt-log.txt` is no longer
  written.
- Release builds no longer keep the Bluetooth link counters only the developer
  Diagnostics show, and the old unused play-notice timer is gone (room for this).
- The log is inert in the release package: without `/.echo/bt-log.on` nothing
  is recorded and no file is created.

**Volume with the wheel**
- While the volume bar is showing (after VOL+/VOL- or a headphone volume
  click), each wheel step changes the volume by one step and keeps the bar up;
  once the bar is gone the wheel works as before. Not in Scratch, the games or
  Music Quiz, and not while the screen is off or locked.

**Favorites are the rated songs**
- Music › Favorites (Preferiti) used to list favorite albums, but on the Neo
  nothing could add one (no Menu key, and holding OK is play/pause), so it was
  always empty. It now lists, like a click-wheel menu: **Shuffle** (Casuale),
  which plays every song rated at least one star in random order and opens
  Now Playing (it turns Shuffle on, as the shuffle button in Now Playing
  does), then **★★★★★** to **★**, each with its number of songs. Rows with no
  songs stay, with 0, like an empty playlist, so the five ratings are always
  in the same place; opening one says "Rate songs in Now Playing". A star row
  opens the songs with exactly that rating in library order (album title,
  then album artist, disc and track number), shown as "Title - Artist" with the length; OK plays
  the list from that song (next/previous stay in the list, Shuffle and Repeat
  as set; Shuffle Albums shuffles a star list by song) and the queue comes
  back after switching off.
- A rating saved in Now Playing is in the lists at once, and a playing star
  list or Shuffle follows it (a song taken out of the playing list keeps
  playing; the next one comes from the updated list). OK on the rating page
  without changing the stars no longer writes `ratings.bin`.
- The lists come from `/.echo/ratings.bin` (format unchanged) matched against
  the library once per start, the first time Favorites or a star queue needs
  them: one read of the 4 KB file, then each music track's path hash (two
  library reads per track, stopping once every rating is matched), with
  `hal_audio_service` every 16 tracks so playback never starves. The result
  is a 4 KB table in RAM (up to 1,024 rated songs, the file's size) grouped
  by stars; counts and rows then cost no card reads, and a new rating moves
  one entry. A USB Storage session or a new library rebuilds it. Nothing runs
  while Favorites is not open. Host test: 3,000 songs with 1,000 rated index
  in about 10 ms on the Mac with 5,996 library reads.
- The album favorites are gone from the firmware: the hold-to-favorite paths
  in the lists and in Cover Flow, the ★ on favorite albums and their toasts.
  An existing `favorites.bin` is never touched, so 1.0 finds its favorite
  albums unchanged; new cards no longer get one (1.0 makes its own). A resume file saved while a star list
  plays is refused by 1.0 (it only knows the older list kinds), which then
  starts without resuming.

**Fixed**
- List titles that the firmware names itself (Albums, Artists, All Songs,
  Playlists, Folders, Genres, Audiobooks, Podcasts…) showed in English on the
  player with Italian chosen: the header drew a copy kept in RAM, and the
  language pack only translates text from the firmware image. The header now
  draws the original text.
- Open-file slots ran out: the player can keep eight files open at once, and
  the library and covers files were opened again without closing the old
  handle after every music check, rescan and USB Storage session (and the
  first-start check of a new firmware). After a few of them there was no
  slot left and tracks failed to open. Both files are now closed before they
  are opened again and while a rescan runs (and opened again if the rescan
  fails); the scan's own file and folder are closed when it ends, and the
  track opener closes its previous file first. The storage layer now gives
  every open a fresh handle, so a handle kept from before a USB session can
  no longer close a file opened since. Host tests run 50 USB sessions,
  rescans and music checks with the device's eight slots and check that the
  count stays the same and a track still opens.
- Lyrics: Back from the Lyrics page could freeze the player. The page keeps its
  text in the memory of the big cover, and on the way back Now Playing loads the
  cover there while the slide still draws the Lyrics page, which then read the
  cover pixels as text and ran off the end of memory. The page now draws nothing
  once the cover has taken its memory and reads the lyrics again if it comes
  back. Scrolling is now a jump to the new line instead of an animation (and the
  page only redraws when something changes).
- Scratch and games no longer take the wheel, OK and volume keys while the
  screen is off (after a 1 s Power lock or the screen timeout) or the wheel
  lock is up: before, they kept scratching, playing and could even leave the
  game in a pocket. In the dark the keys now behave as on every other screen,
  and the Scratch record and the VOL+ cut, which the sound mixer reads
  straight from the hardware, stay still until the screen is lit and
  unlocked.
- The first-start language question is kept until a language is chosen: the
  player used to save English as soon as anything saved the settings (screen
  timeout, 1 s lock, 3 s off, Back), so the question never came back. Until
  then the player shows English and asks again at the next start. A charger
  connected at that first start no longer covers the question with the
  Charging screen.
- Switching headphones while others were connected sent the disconnect
  command about twenty times; a late reply cancelled the new connection and
  Bluetooth restarted ("Restarting Bluetooth...") before connecting. One
  disconnect is sent, and its reply no longer cancels a connect started after it.
- Bluetooth is no longer switched off, on and reconnected on its own after a
  USB Storage session or a rescan; only power-on connects to the last
  headphones. The first headphone key after a Bluetooth restart is no longer
  lost.
- Wired headphones already plugged in at power-on now turn Bluetooth off, as
  plugging them in later does. The 5-minute Bluetooth auto-off does not count
  while the Pair page is searching with the screen on; once the screen goes
  dark it counts again, so the module is not left on until the battery runs
  down. A second disconnect is no longer sent when a status reply arrives
  before the module confirms the first one.
- Keys: a release lost while the key queue was full (player busy) left the
  key held, so a volume key could run the volume to the top; it is now sent
  once there is room. Keys pressed during a USB Storage session, and
  headphone keys sent meanwhile, no longer run after it; a volume key
  pressed just before the session or let go under the "Unplugged before
  ejecting" notice is no longer left held.
- "Unplugged before ejecting" and the USB failure notices give up after 30 s
  instead of keeping the screen lit until a key is pressed. Switching off
  (Power held, auto-off, low battery, sleep timer) now also powers the
  Bluetooth module down, which matters on a charger.
- Headphone next/previous are ignored while the Music Quiz is on top (they
  changed the quiz clip); play/pause and volume still work.
- Bluetooth log: on a card with no room for `bt-log2.txt` the log stops for
  that session instead of retrying every 10 s.
- The volume bar (and the wheel acting as volume) came back after about 25
  days without switching off. The Charging screen now closes when the cable
  is pulled.
- Scratch: after a USB session started from Scratch, its sample kept
  looping over the music; it is now stopped. VOL+ and VOL- together on
  Charging over a game no longer loads Scratch over the game (going back
  crashed).
- Playback: a Previous or a jump back in the last moments of a track (about
  2 s with the gap) no longer forgets the next track, so the album or
  audiobook goes on. After many hours of continuous playback (about 6 h at
  192 kHz, 27 h at 44.1 kHz) the audio no longer crackles. A FLAC resumed in
  the 2 s gap after its end no longer says "Couldn't read the track". Leaving
  the Music Quiz over paused music lets the audio hardware switch off. A
  rescan with a track loaded saves its position first. Tracks whose path is
  longer than 255 bytes are left out of the library (they could not seek or
  resume), and a too-long path no longer leaves the previous track playing.
- An old `neo_scan.bin` from another build is refused instead of crashing
  the rescan (it now carries the firmware's fingerprint, like
  `neo_scratch.bin` and the games).
- Opus: the first moment (about 7 ms) of every Opus track was noise, heard
  as a click; it now plays as encoded. M4A files with the audio before the
  index (ffmpeg without `+faststart`) were refused about one time in five.
- A track that is refused (22.05 or 32 kHz, damaged, unknown format) no
  longer leaves the DAC, amplifier and second core on at full clock with the
  screen off: they switch off 3 s later, as after the last track.
- Audiobook and podcast bookmarks are written twice (a second copy in the
  same file first), so a battery pulled during a save no longer loses all of
  them; the list keeps the 127 most recent books and episodes (128 before).
- A volume key pressed just before a game or Scratch opened was left held:
  the volume climbed to the limit and the screen never timed out. The
  Charging screen is no longer stacked again when it is already under
  Scratch, Now Playing or a menu.
- After about 49.7 days without switching off (auto-off set to never): music
  no longer starts without headphones for 4 s, plugging wired headphones
  still turns Bluetooth off, and the clock and alarm no longer jump by about
  17 hours.
- Memory card: a folder that cannot be opened no longer hides every folder
  after it in the library, a damaged long file name no longer overwrites the
  card's FAT cache, and a crafted `.wma` can no longer overflow the stack
  during a rescan.
- Switching off inside the Music Quiz (Power, auto-off, low battery, sleep
  timer) now saves the music the Quiz will go back to, so the next start
  resumes there instead of at an older point.
- After a crash screen ("FAULT") Power held for 2 s switches the player off,
  the backlight goes off after a minute and the player switches itself off
  after 10 minutes (before, it stayed lit until the battery was empty);
  Bluetooth is cut at once. Key Test shows all eight keys, Power included.
- The Charging screen no longer opens over Scratch or a game: Scratch kept
  scratching under it, and waking could stack a second Now Playing above.
- Audiobook and podcast details are no longer cut ("Capitolo 3 di 12",
  "1:02:03 rimanenti"). Italian empty-list messages wrap instead of ending
  in "…". OK pressed just before the wheel preview ends jumps instead of
  pausing. Now Playing no longer piles up copies on the screen stack, which
  now holds 12 screens, so it opens even six folders deep.
- Up Next draws all 12 rows. Simulator only (the Neo has no Menu key): Menu
  in the Music Quiz no longer opens Now Playing, and Menu on the Pair page
  ends pairing.

**Play Next, Up Next and Shuffle Songs**
- Hold OK for a second on a song in any song list (album, All Songs,
  playlist, star list, folder…): the song menu offers **Play Next** and **Add
  to Up Next**, as on the iPod. Until now holding OK was always play/pause, so
  the menu could not be reached on the Neo. With nothing loaded, holding OK
  on a song plays the list from it (a song started from an empty queue had
  no list behind it and could not resume after power-off). On rows that are
  not songs, and
  on every other screen, holding OK is still play/pause.
- Music › **Up Next** (Successivi) opens the queue: the song playing, the
  queued songs and what follows in the list. The row is shown only while
  songs are queued (a Music row is cheaper than a seventh Now Playing control
  and needs no new key). The queue (up to 100 songs) is kept in
  `/.echo/upnext.bin` across restarts and works with every list, star lists
  included.
- Music › **Shuffle Songs** (Brani casuali) plays the whole library in random
  order and opens Now Playing. Like Favorites › Shuffle it turns Settings ›
  Playback › Shuffle to Songs, which stays on afterwards, as on the iPod; if
  nothing can play (no headphones, empty library) the previous setting is
  put back. Favorites › Shuffle with no rated song now says "Rate songs in
  Now Playing" instead of doing nothing.

**Now Playing**
- A quick double OK shows the controls row (◀◀ ▶‖ ▶▶, shuffle/repeat, rating,
  lyrics) without pausing or resuming, so you can rate a song while it
  plays. The play/pause of a single tap already waits out the 300 ms
  double-tap window, so nothing is heard. With the controls, a seek preview
  or the rating open, a double OK closes them as before. The single tap is
  unchanged (play/pause and the controls); Back is Power.
- Seeking with the wheel: detents less than 80 ms apart move 15 s instead
  of 5 s, so a long podcast can be crossed in a few turns.
- Rating a song when `ratings.bin` already holds 1,024 rated songs shows
  "Favorites is full (1024 songs)" instead of quietly putting the stars back
  to 0.

**Keys**
- With the screen off and Side buttons on Volume (the default), holding
  VOL+ / VOL− for a second skips to the next / previous song (audiobooks and
  podcasts: 30 s forward / 15 s back); a tap still changes the volume. With
  the screen on, holding them still ramps the volume.
- Search, Custom EQ, Music Quiz and Stopwatch take every OK at once: two
  fast taps type two letters (or step twice) instead of leaving the screen
  and losing the text. Back there is Power.
- A Power tap that reaches the home menu is no longer followed by a screen
  off when the next tap comes within 0.7 s, so going back quickly does not
  overshoot.
- USB DAC: holding Power or OK for a second and letting go leaves DAC mode,
  as Back held did on the Echo Mini (before, only unplugging did). The USB
  product name (sound output and drives on the computer) and the DAC notice
  say "ScratchPod" on the Neo; VID/PID are unchanged, and Windows may keep
  showing the old name it cached. Not yet tried on a Neo.

**Extras**
- **Stopwatch** is a real one: Start/Pause and Lap/Reset buttons (wheel to
  choose, OK presses at once), tenths of a second, the last lap under the
  time, and it keeps running while you use other screens.
- **Alarm and Clock are removed.** The Neo has no clock that survives
  switching off, so the alarm could be set and then never ring (and it kept
  the player from switching itself off). The alarm fields stay in
  `settings.bin` and are written back unchanged, so older firmware reads the
  same file.
- Quiz Italia and Parole in Giro (Italian-only text) are listed in Games
  only when the language is Italian.

**Settings and messages**
- Settings › Audio › Output is gone on the Neo: it has one 3.5 mm jack and
  both choices did the same. Side buttons values are now Volume / Tracks /
  Both (Volume / Brani / Entrambi), which fit beside the label.
- Rescan library asks first (Cancel is the default): one stray OK used to
  stop the music for a full rescan.
- About counts the songs, artists and albums the Music lists show (spoken
  word and placeholder groups were counted too) and adds up the hours of
  those songs. Capacity and free space are not shown: exFAT cards keep no
  free count and a full scan does not fit.
- With no card (or no library) Music says "Insert an SD card with music. The
  library is built at start-up.", centred; it used to mention a PC indexer
  the Neo does not need. A missing or mismatched `neo_scratch.bin` says
  "Copy Neo support files to the SD card" instead of showing file paths.
  "isn't supported yet" became "isn't supported".
- New cards no longer get an empty `favorites.bin` or `neo-bt.txt` (the
  latter only in developer builds with `ECHO_DEV_LOGS`).
- Simulator: only firmware text is translated, as on the device; library
  names such as a genre called "Classical" are never translated.
- The user guide (`docs/user-guide.md`, Italian `docs/user-guide.it.md`) is
  new and written for the Neo; it replaces the Echo Mini guide inherited
  from EchoPod.

**Code space**
- `board/audio.c`, `board/bluetooth.c` and `app/bluetooth_manager.c` are built
  with `-fno-data-sections`, so their statics are reached from one anchor
  instead of one literal-pool address each: 808 bytes less code. With the
  wheel clicker removed this paid for the 1.1 features. The Echo Mini
  self-updater is no longer built into the Neo firmware (the Neo is updated
  by its own bootloader from `DP3_V*.IMG`; the updater probed the internal
  drive for `HIFIEC*.IMG` after every eject). Removing the album favorites
  paid for the rated Favorites. Removing Alarm and Clock (about 2 KB) and
  the Neo's Output setting paid for Up Next, Shuffle Songs, the Stopwatch
  and the key changes. Code + data is 168,268 of 171,028 bytes (2,760 free),
  data RAM ends at `0x03046890` (limit `0x0304A000`; the ratings table is
  4 KB, the album favorites gave back 1.5 KB), high RAM at `0x0308CE70`
  (limit `0x0308D000`).

**Removed**
- The wheel clicker: no click sound on wheel steps any more and no Clicker row
  in Settings > Playback. A settings file saved with Clicker on or off loads as
  before; the old byte is simply ignored.

## ScratchPod 1.0 — 2026-12-23

First public release of **ScratchPod**, based on NeoPod v1.8.2 by danielNZ27
(itself a port of EchoPod by BasilSkyWalk). Modified by treem8h, 2026.
Firmware image: `DP3_V200.IMG`. The firmware identifies itself as `ScratchPod 1.0`.

Changes since NeoPod v1.8.2 (internally 1.8.3 to 1.9.4):

**Languages**
- English and Italian, switched at runtime in Settings > Language (kept in English,
  like the classic player) and asked on the first start. The Italian text is
  `/.echo/lingua-it.bin`; without it the player stays in English. The games follow
  the chosen language (Quiz Italia and Parole in Giro stay Italian).

**Scratch mode**
- A turntable-style Scratch mode, loaded from the card (`/.echo/neo_scratch.bin`):
  the wheel scratches the selected sample by position, VOL+ is the cut (held = mute),
  VOL- the cue (held 1 s = leave), OK the motor / next sample, OK held + wheel the
  Scratch volume. It plays over the music or, with nothing playing, on a silent bed.
- Five scratch samples in `/.echo/scratch/` and an optional tuning file
  `/.echo/scratch.txt`, read each time Scratch opens.

**Interface**
- One classic click-wheel player look: glossy title bar, Now Playing with tilted
  cover and reflection, Cover Flow, volume bar on the VOL keys, centred HUD notices,
  USB / USB DAC / charging screens, clicker on wheel detents.
- Now Playing controls on a tap of OK; song ratings from Now Playing.
- Lyrics for FLAC files (`LYRICS` / `UNSYNCEDLYRICS` tags); timed `[mm:ss]` lines
  follow the song with a quiet highlight.
- Music > Search with an on-screen letter wheel.
- Equalizer as the classic preset list; Volume Limit; Gapless On/Off; wheel lock.
- Audiobooks and Podcasts shelves always on the home menu.
- Back to Now Playing: an idle menu returns to Now Playing while music plays
  (Settings > Display & Controls, Off / 5 s / 10 s / 30 s, default 10 s).
- Power: tap = back (screen off at the main menu), hold 1 s = lock at once
  (music keeps playing), hold 3 s = turn off.
- Settings > About: songs, artists, albums, music hours and version.
- A short, dry mechanical clicker sound.

**Extras**
- Alarms, Clock, Sleep Timer, Stopwatch and Games.
- Music Quiz built in, plus eleven original games on the card
  (`/.echo/games/`): Groove Chain, Bass Defense, Cable Snake, Crate Breaker,
  Crate Drop, Minigolf DJ, Note Runner, Parole in Giro, Quiz Italia, Solitario,
  Vinyl Dash.
- A small game SDK (`docs/game-sdk.md`) with a Mac harness and preview tool.

**Battery and Bluetooth**
- Core 1 and the main loop sleep between ticks, the panel sleeps with the screen
  off and refreshes at about 45 Hz when still, static screens are drawn only when
  they change, the audio output powers down after a 15 s pause, Dim before off.
- Bluetooth connects only when you choose a device (two tries at start-up if the
  last output was Bluetooth), turns off after 5 minutes with nothing connected,
  when wired headphones are plugged in and in USB DAC mode.
- Opt-in battery log (`/.echo/battery-log.on`).

**Packaging**
- Version string `ScratchPod 1.0`, no boot logo or text, image `DP3_V200.IMG`.
- Licences and credits: `NOTICE`, `THIRD-PARTY-NOTICES.md`, `CREDITS.md`.
- The NeoPod release binaries are no longer kept in git; they remain available
  from the [NeoPod repository](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware).

**Upgrade:** see the README: copy the card files that the flasher does not
copy (`neo_scratch.bin`, `games/`, `scratch/`, `scratch.txt`), flash
`DP3_V200.IMG` from recovery, then let the flasher copy the six companions.
Settings, library and saved Bluetooth devices are kept.

## NeoPod history

The entries below are NeoPod's own changelog, kept for reference. They
describe NeoPod at the time and are not a list of ScratchPod features: for
example the eight named EQ user presets were later folded into one Custom
curve, and the Menu and Back keys belong to the Echo Mini (the Neo has
neither). For what ScratchPod does today, see docs/user-guide.md.

## v1.8.2 — 2026-11-01

Firmware image: `DP3_V182.IMG`. Production package: `NeoPod-v1.8.2.zip`.

- Stop menu and list selection from wrapping. Pressing up on the first item or down on the last item now keeps the selection in place instead of jumping to the opposite end. Fast scrolling already stopped at the ends.
- Retain the v1.8.0 wired-headphone pull-bit fix, production release settings, and both the graphical and Python updaters.

**Upgrade:** extract the complete ZIP and flash `DP3_V182.IMG` with `flash-neo.exe` or `python flash-neo.py DP3_V182.IMG`. Settings, library, artwork and Bluetooth records are preserved; no rescan is needed.

## v1.8.0 — 2026-11-01

Firmware image: `DP3_V180.IMG`. Production package: `NeoPod-v1.8.0.zip`.

- Apply GPIO0.13 pull register bit **1** automatically on every boot. The owner confirmed this setting resolves wired headphone removal/reinsertion on the v1.7.9 diagnostic build. Bit 0 produced an unstable unplugged signal and repeated pause/resume. Keep the existing 150 ms removal / 1.2 s insertion filter and preserve manual pause.
- Build production firmware with `ECHO_RELEASE=ON` and `ECHO_JACK_DIAGNOSTICS=OFF`. No Diagnostics home entry, interactive pull-bit control, transition counters or experimental DAC detector runs in the release. Bluetooth handling is retained.
- Ship both the Python CLI and the standalone Windows GUI EXE. The three-page updater validates matching firmware/companions, shows a passive red/green recovery indicator, keeps the activity log visible, tries normal reset (0) first, and offers safe ejection.
- Retain the local v1.7.1–v1.7.5 improvements: library Stats, confirmed Bluetooth link indication, status-bar Bluetooth icon, 3.5 mm-only output settings, and automatic pause/resume.
- Generate firmware and helper manifests, verify the package with the shipped flash engine, and package all six `.echo` companions in the ZIP.

**Upgrade:** extract the complete ZIP, enter recovery manually, and use `flash-neo.exe` or `python flash-neo.py DP3_V180.IMG`. Settings, library, artwork and Bluetooth records are preserved; no rescan is needed.

**Hardware evidence:** pull bit 1 was confirmed by the owner on the diagnostic build. Production uses that same setting with diagnostic instrumentation disabled. The earlier description of bit 0 as a disabled pull was not established; use register-bit terminology.

## v1.7.5 — 2026-11-01

Firmware image: `DP3_V175.IMG`.

- Match stock Neo GPIO0.13 input configuration by explicitly disabling its internal pull resistor. Replace the short sample-count filter on Neo with time-based debounce: 150 ms continuous removal and 1,200 ms continuous insertion. A return to the stable state cancels the candidate transition, so brief false insertions cannot immediately auto-resume music.
- Remove the 4.4 mm output choice on Neo; only Auto and 3.5 mm remain. Migrate old balanced settings to 3.5 mm and force the Neo DAC to its 3.5 mm volume profile. Preserve the settings-file format for compatibility.
- Replace the unused balanced-jack diagnostics row with the debounced Headphones status. Neo has one 3.5 mm headphone jack.
- Keep Bluetooth pairing, link confirmation and auto pause/resume behavior unchanged.
- Added tests for repeated noisy insertion pulses, clock wrap, actual-board pull configuration, stable replug and legacy output-settings migration.

**Upgrade:** run the included helper against `DP3_V175.IMG`. It copies the matching companion files after reboot. Wired electrical behavior still requires hardware confirmation.

## v1.7.4 — 2026-11-01

Firmware image: `DP3_V174.IMG`.

- Fixed Neo wired-jack detection: the unused active-low balanced detect input is now held logically inactive, instead of always reporting balanced headphones. GPIO0.13 once again determines wired insertion/removal, allowing v1.7.3 automatic pause/resume to receive real events. GPIO2.8 remains reserved for DAC mute.
- Added a host regression test compiling the actual Neo board jack adapter with simulated GPIO transitions and debounce. Bluetooth connection and pause/resume logic is unchanged.
- Updated the Windows flash helper to wait at completion: Press Enter to safely eject DAP Neo, or close the window to leave it mounted. Enter requests Windows safe removal of the identified USB parent, covering both drives; a Windows veto is reported without claiming it is safe to unplug. `--no-eject-prompt` supports unattended completion.
- The owner confirmed the updated reset/companion-copy workflow completed on hardware.

**Upgrade:** run the included `flash-neo.py` against `DP3_V174.IMG`; it installs the matching `.echo` companions after reboot. Preserve settings, library and saved devices. No rescan is required.

## v1.7.3 — 2026-11-01

Firmware image: `DP3_V173.IMG`.

- Pause active music when wired headphones are unplugged or a confirmed Bluetooth connection is lost. Resume an automatically paused session when wired headphones are inserted again or Bluetooth reconnects and its audio stream is ready.
- Preserve manual pause: connecting headphones alone never starts music that was already paused. Manual playback controls cancel pending automatic resume.
- Ignore wired jack changes while Bluetooth is connected, and preserve playback position across automatic pause/resume. The resume marker is session-only and cleared when the output is released.
- Retains v1.7.2 Bluetooth status confirmation, Stats without free storage, and the top-bar Bluetooth icon.

**Upgrade:** flash `DP3_V173.IMG` and replace `.echo/neo_scan.bin` from the matching build. Preserve settings, saved devices, library and artwork. No rescan is required.

## v1.7.2 — 2026-10-31

Firmware image: `DP3_V172.IMG`.

- Fixed false Connected/disconnected cycling during saved-device reconnect attempts. CH/CHOK command acknowledgements now trigger a status query; only a complete CQO/CQo connected report confirms the link. Keep the Connecting state and timeout while waiting for confirmation, with periodic status polling after acknowledgement. Audio routing and the solid Bluetooth icon wait for the confirmed link.
- Removed free storage from Stats at the owner's request. Stats retains total songs, artists, albums, and total music hours/minutes.
- Retained the v1.7.1 top-bar Bluetooth icon: hidden when Off, flashing while disconnected, solid when connected.
- Added regression tests for repeated acknowledgements with headphones off, timeout, late notices, and successful connection once headphones become available.

**Upgrade:** flash `DP3_V172.IMG` and replace `.echo/neo_scan.bin` with the matching file. Preserve settings, saved devices, library and artwork. No rescan is required.

## v1.7.1 — 2026-10-31

Firmware image: `DP3_V171.IMG`.

- Added **Settings → System → Stats** with scanned-library song, artist and album counts, free MicroSD storage, and total indexed track duration in hours and minutes.
- Stats refresh when opened. Library duration and FAT16/FAT32/exFAT free-space scans run in bounded steps; pending values show Calculating and read errors show Unavailable.
- Added a Bluetooth symbol beside the playback icon in the top bar, in both themes: hidden when Bluetooth is Off, flashing every half second while On and disconnected, and solid while connected (including paused playback).
- Retained v1.7.0 Bluetooth pairing, saved devices and playback transition behavior.

**Upgrade:** flash `DP3_V171.IMG` and replace `.echo/neo_scan.bin` with its matching companion. Preserve settings, Bluetooth devices, library and artwork. No rescan is required unless the library has changed.

## v1.7.0 — 2026-10-31

Firmware image: `DP3_V170.IMG`. [Release notes and upgrade instructions](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware/blob/main/release/RELEASE-v1.7.0.md).

- Added working Bluetooth audio for the Neo, with Settings → Audio → Bluetooth, an On/Off toggle, explicit device discovery/pairing and up to six saved devices. Bluetooth defaults to Off and remembers the chosen setting.
- Added saved-device Connect, Disconnect and confirmed Forget actions. Automatic reconnect uses saved addresses only, pauses in Pair new device and never falls back to the new-pair command. Device discovery and matching names do not authorize pairing.
- Start audio automatically after an approved connection settles; preserve the connection when leaving the menu. Persist the device list and preferred device in a checksummed `.echo/bluetooth.bin` file.
- Follow the Neo's stock GPIO2.1 audio route while preserving its DAC-enable and OK-button pins. Handle stock uppercase/lowercase connected reports and explicit disconnect statuses.
- Fixed the reported Bluetooth play/pause/skip pop: PCM fade-out holds a silent tail, a dedicated DMA loop feeds zeros during pauses and same-rate track loading, and resume rejoins the music ring at the paused stereo frame with a fade-in. Keep the external DAC's mute/volume state steady during these transitions and settle initial DAC setup before module unmute.
- Added a saved UART diagnostic trace at `.echo/neo-bt.txt` after a disconnect/off and regression tests for explicit pairing, reconnect policy, status handling, PCM transitions and DMA resume.
- The owner confirmed the exact V170 image plays correctly and resolves the reported popping on the physical Neo/headphone setup. Other headphones and sample-rate transitions are not comprehensively tested.

**Upgrade from v1.6.2:** flash `DP3_V170.IMG` and replace `.echo/neo_scan.bin`. Other decoder and boot files are unchanged. Preserve settings, saved devices, library and artwork. Downloads are individual files.

## v1.6.2 — 2026-10-31

Firmware image: `DP3_V162.IMG`. See [release notes](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware/blob/main/release/RELEASE-v1.6.2.md) for details and upgrade instructions.

- Added a separate **classic click-wheel player** theme under Settings → Display & Controls → Theme, with silver headers, white menus, blue highlights and a full-height home menu.
- Added dark classic Now Playing with larger 184 × 184 artwork and blue progress, retaining NeoPod's playback, volume, shuffle/repeat and seek controls. Theme selection persists; the original theme and button colour remain available.
- Replaced the text boot splash with full-screen 240 × 320 artwork loaded from `/.echo/boot.rgb565`, fading from black using the existing strip buffer. Missing or invalid artwork falls back to text. Added the artwork converter and packaging step.
- Improved Cover Flow rendering speed during motion and capped animation time steps to prevent slow frames from snapping through transitions; smoothing returns at rest. Preserved readable text in the light theme.
- Corrected header alignment in both themes: titles down two pixels; playback/battery/charging/percentage indicators down one pixel from their original positions.
- Fixed the eight-label/twelve-row browser cache mismatch. Folders, All Songs, Albums and Artists now populate all twelve visible rows.
- Added **Song name - Artist** labels to All Songs, with horizontal scrolling for long selected entries after the existing pause.
- Corrected device version reporting to v1.6.2, updated the image version/build date, and expanded the code allocation within the stock module limits.
- Added regression coverage for the new UI behaviour and refreshed the cover fixture to the current artwork dimensions.

**Upgrade:** flash `DP3_V162.IMG` and merge the matching `sd-card/.echo` files, including `boot.rgb565` and `neo_scan.bin`, into the SD card. Preserve existing settings, library and covers; no rescan is required from v1.6.1.

## v1.6.1 — 2026-10-31

Firmware image: DP3_V161.IMG. This release brings high-quality album artwork scaling with real-time bilinear interpolation, Floyd-Steinberg dithering, and a 5-category Settings menu.

### High Quality Album Artwork Upgrade
- Upgraded stored album art resolution from 112×112 to **128×128** (+31% pixel resolution) with **64×64** half-size thumbnails.
- Added real-time hardware-optimized bilinear interpolation (color_bilinear) in quad and column scaling. Album art on the Home Menu (128×128 → 170×170), Cover Flow center (128×128 → 150×150), and perspective side quads appear smooth and naturally filtered without blocky nearest-neighbor pixelation.
- Fixed blue line artifacts: isolated and blended 5-bit red, 6-bit green, and 5-bit blue channels independently in color_lerp with rounding (+128u) before packing into RGB565.
- Added 2D Floyd-Steinberg error-diffusion dithering for cover export, eliminating 16-bit RGB565 gradient banding.
- Fixed Now Playing layout: explicitly set PORTRAIT_COVER_SIZE = 112 downsampled from 128, preserving clean 6px spacing above the song title.
- Preserved rescan stability with static BSS allocation and 14.8 KB of free headroom in internal SRAM.

### Categorized Settings Submenus
- Replaced the single 15-item flat list with 5 categorized submenus:
  1. **Playback:** Shuffle, Repeat, ReplayGain
  2. **Audio:** Equalizer, Gain, Output (3.5 mm / 4.4 mm)
  3. **Display & Controls:** Brightness, Screen timeout, Button colour, Side buttons, Start screen
  4. **Power & Sleep:** Sleep timer, Auto off
  5. **System:** USB mode, Rescan library
- Full native ScreenStack integration with chevrons and instant Menu/Back button popping.

## v1.5.2 — 2026-10-31

Firmware image: `DP3_V152.IMG`. This release collects the changes since v1.4.7,
including the V151 FLAC fix and V152 Custom EQ controls confirmed on a DAP Neo.

### Fixed: scratchy FLAC playback with very short blocks

- Fixed a decoder handoff bottleneck exposed by a 24-bit / 44.1 kHz FLAC using
  **47-sample blocks**. Previously each block occupied one of two PCM slots,
  leaving only about **2.13 ms** queued between the decoder and playback engine.
- Short blocks now accumulate in the existing PCM slots before publication,
  targeting at least 2,048 samples per slot. For 47-sample blocks, each slot holds
  2,068 samples; two slots provide approximately **93.8 ms** of queued PCM.
- Input bytes are released after each decoded block so the compressed-data ring
  can refill while an output batch is still being assembled.
- Final partial batches are delivered before the end/error marker. Seeking drops
  unpublished batches and starts the new stream with fresh batch state.
- Added checks for output capacity and contiguous sample positions while batching.
- Uses the existing PCM slot allocation; no additional PCM buffers are needed.
- Keeps the 32 KiB SD refill budget and ring-filling playback pump introduced
  after v1.4.7.
- Avoids unnecessary 64-bit gain arithmetic at unity gain and repeated checks of
  flat/disabled EQ for every output sample pair.
- Retains hardware LPC restoration for larger FLAC blocks using the accelerator's
  existing split-DMA implementation, and optimized software LPC restoration.

The reported full-length track decoded sample-for-sample identically to FFmpeg,
both directly and through streaming with two input-ring sizes. The owner then
confirmed the updated firmware eliminated the scratchiness on the actual Neo.
This fix does not require converting or changing the original music file.

### Custom EQ designed for the Neo

- Replaced Echo Mini's fixed landscape slider coordinates with a layout derived
  from screen dimensions. All five bands fit the Neo's **240 × 320** display.
- Portrait layout shows every frequency, slider and signed gain value, together
  with the selected band's full frequency/gain heading and separate control hints.
- Turn the **wheel** to select a band; selection wraps through all five bands.
- Press **OK** to enter adjustment mode, turn the wheel to raise/lower gain,
  then press **OK** again to confirm and save.
- Wheel events now reach the Custom EQ controls directly. Physical volume buttons
  continue to control playback volume through Neo's existing global handling.
- Gain changes apply live while EQ is enabled and stay within **−12 to +12 dB**.
- The existing Back gesture leaves the screen; confirming or leaving saves settings.

### Equalizer and ReplayGain

- Added a fixed-point five-band EQ: **100 Hz, 300 Hz, 1 kHz, 3 kHz, 10 kHz**.
- Added built-in presets, custom gain editing and up to **eight named user presets**,
  with save, load, overwrite and delete controls.
- Added ReplayGain **Off / Track / Album** settings, tag probing across the supported
  audio sources, peak-based anti-clipping and gain transitions between tracks.
- Added persistent EQ/ReplayGain settings, backward decoding of legacy settings,
  validation of gain values and stored presets, and hardware application on load.
- Added output/DAC diagnostic state for playback, volume, DSP and underrun inspection.

### AAC-LC, Opus and library support

- Added dedicated Core 1 AAC and Opus programs, selected on demand during playback.
- Integrated the Helix fixed-point AAC decoder and MP4/M4A probing/seeking support.
- Integrated fixed-point libopus with Ogg packet handling, pre-skip trimming,
  duration/seeking support and continuation after input starvation.
- Added `AAC` and `OPUS` format indicators to Now Playing and format plumbing in
  the player/HAL.
- Added `.opus` library recognition, Vorbis/Opus tag handling and embedded Opus
  cover extraction, including reads that move backward within an Ogg stream.
- Extended packaging/build targets for `neo_aac.bin` and `neo_opus.bin` alongside
  the existing FLAC, MP3 and scanner companions.
- Added decoder source/license credits for EchoPod Enhanced, Helix AAC and libopus.

### Verification and developer tools

- Added synthetic high-bitrate 24-bit / 44.1 kHz and 47-sample-block FLAC fixtures;
  no commercial music is included in the repository or release.
- Added tests for tiny-block batching, two queued batches, tail handling, seeking,
  input-ring wraparound and sample-exact output.
- Added accelerator tests covering full 4,096/4,608-sample blocks, EQ output tests,
  wheel wraparound, gain bounds, live DSP changes and confirmation saving.
- Added a host FLAC decode probe and optional full-file streaming comparison.
- Rendered and visually checked portrait EQ selection and adjustment states.
- Device build, image header/CRC checks and companion decoder CRC checks pass.
- Host FLAC, streaming, accelerator, EQ, ReplayGain, settings and Custom EQ suites
  pass. The full Neo-configured host run passes **109 of 117** suites. The eight
  failures are `test_toast`, `test_app`, `test_test_pattern_screen`, `test_dac_sequence`,
  `test_key_ladder`, `test_panel`, `test_audio_engine` and `no_comments`. The full
  suite is not claimed fully passing; see the release notes for details.

### Installation and upgrade requirements

Download the complete release ZIP, or the firmware and all five companion files:

| File | Destination / purpose |
| --- | --- |
| `DP3_V152.IMG` | Firmware image, installed using the existing Neo update procedure |
| `neo_flac.bin` | MicroSD `/.echo/`; includes the tiny-block playback fix |
| `neo_mp3.bin` | MicroSD `/.echo/`; MP3 decoder |
| `neo_aac.bin` | MicroSD `/.echo/`; AAC decoder |
| `neo_opus.bin` | MicroSD `/.echo/`; Opus decoder |
| `neo_scan.bin` | MicroSD `/.echo/`; library scanner and metadata/artwork |

- **From v1.4.7 or earlier:** install the firmware and replace/add all five matching
  companion files. Updating only the firmware does not install the FLAC fix.
- **From the tested V151 package:** update the firmware image and `neo_scan.bin`.
  The four audio decoder binaries are unchanged from V151, but the scanner overlay
  changed with the V152 build and must match the firmware.
- Merge the `.echo` folder. Preserve your existing settings, library, covers and
  other data; do not delete the folder to upgrade.
- Decoder programs continue loading from microSD. This release does not enable
  the unverified internal-storage decoder loader.
- EQ and ReplayGain intentionally process audio when enabled; sample-exact neutral
  playback checks do not imply bit-perfect output with those effects active.

## v1.4.7

Previous public NeoPod release. Includes the Neo hardware port, portrait interface,
wheel/OK navigation, FLAC/MP3/WAV playback, artwork/library support and Rockusb
update/recovery tooling. See its GitHub release and repository history for details.
