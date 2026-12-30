# ScratchPod user guide (Fosi DAP Neo)

This guide covers ScratchPod 1.1 on the Fosi Audio DAP Neo: every key, menu
and feature as the firmware works today. Installing, updating and going back
are in the [README](../README.md#install). [Italiano: user-guide.it.md](user-guide.it.md)

ScratchPod is an independent hobby project, not affiliated with Fosi Audio or
Apple. Use it at your own risk (see the README's safety section).

## The keys

The Neo has a click wheel with an OK button in the middle, VOL+ and VOL− on the
side, and Power. There is no Menu or Back key: Back is a tap on Power (or a
quick double OK in most screens).

| Key | What it does |
| :--- | :--- |
| Wheel | Scroll. In Now Playing: choose a point in the song (see below). |
| OK, tap | Select. In Now Playing: play/pause and show the controls row. |
| OK, double tap | Back. In Now Playing: show the controls row without pausing. In Search, Custom EQ, Music Quiz and Stopwatch every tap counts as a tap. |
| OK, hold 1 s | Play/pause, from any screen. On a song in a list: Play Next / Add to Up Next. |
| Power, tap | Back. On the home menu: screen off (a tap that comes less than 0.7 s after a Back is ignored, so you cannot overshoot). |
| Power, hold 1 s | Lock: screen off at once, the music keeps playing. |
| Power, hold 3 s | Switch off. |
| VOL+ / VOL− | Volume, and the volume bar shows. Turn the wheel while the bar shows to keep changing the volume. See *Side buttons* for other choices. |
| VOL+ and VOL− together | Open Scratch from any screen. |

A single OK waits 0.3 s to see whether a second tap follows; that is how the
double tap works. Search, Custom EQ, Music Quiz and Stopwatch act on every
tap at once instead.

### Screen off and lock

With the screen off (after the screen timeout or a 1 s Power hold):

- OK: play/pause. Double OK: next song.
- VOL+ / VOL−, tap: volume. **Hold 1 s: next / previous song** (in audiobooks
  and podcasts, 30 s forward / 15 s back). This is with *Side buttons* on
  *Volume*, the default.
- Power: wakes the screen. With *Wheel lock* on (default 40 steps), turn the
  wheel a full turn to unlock; nothing else works until then, so the player
  does not wake in a pocket.

## Home menu

Now Playing (while a song is loaded), Music, Audiobooks, Podcasts, Extras,
Settings, Scratch, and Headphones (only with saved Bluetooth headphones and no
wired ones plugged in; it shows the headphones' state and OK opens them).

## Music

| Row | |
| :--- | :--- |
| Cover Flow | Albums as covers; turn to flip, OK opens the album. |
| Artists, Album Artists, Albums, Genres | The usual lists. A song list plays from the song you pick. |
| Folders | The card's folders. |
| All Songs | Every song, by title. |
| Playlists | `.m3u` / `.m3u8` files anywhere on the card (read only). |
| Favorites | Your rated songs (below). |
| Search | Letter wheel (below). |
| Shuffle Songs | Plays the whole library in random order and opens Now Playing. |
| Up Next | The songs you queued. Shown only while something is queued. |

**Shuffle Songs** turns Settings › Playback › Shuffle to *Songs*, as on the
iPod, and it stays on afterwards (set it back to Off there, or with the
Shuffle button in Now Playing). If nothing can play, the setting is left as
it was.

### Play Next and Up Next

Hold OK for a second on a song in any song list (an album, All Songs, a
playlist, a star list…). A menu offers **Play Next** (the song plays right
after the current one) and **Add to Up Next** (it goes to the end of the
queue). With nothing loaded yet, holding OK simply plays the list from that
song. Up to 100 songs; the queue is kept when you switch off
(`/.echo/upnext.bin`).

Music › Up Next lists the song playing, the queued songs and what follows in
the current list. OK on a row jumps to it. On rows that are not songs,
holding OK is play/pause as everywhere else.

### Favorites and ratings

Rate a song in Now Playing: OK to show the controls, turn to the stars, OK,
turn to set 0–5 stars, OK to save. Music › Favorites then shows:

- **Shuffle**: every song with at least one star, in random order, straight
  to Now Playing. Like Shuffle Songs, it turns Shuffle (Songs) on. With no
  rated song it says "Rate songs in Now Playing".
- **★★★★★** to **★**: the songs with exactly that rating, each row with its
  number of songs. A list is in library order: by album title, then album
  artist, then disc and track number. OK plays the list from that song.

Ratings are kept in `/.echo/ratings.bin`, keyed by the file's path: moving or
renaming a file loses its stars. Up to 1,024 songs can be rated; after that
Now Playing says "Favorites is full (1024 songs)" and keeps the old stars
(set a song to 0 stars to free its place).

### Search

Turn to a letter and press OK to add it; *Space*, *Delete* and *Done* are at
the end of the strip. Fast OK taps type each letter (they do not go back).
*Done* moves into the results (artists, albums, songs); Power goes back.

## Now Playing

- **Wheel**: preview a point in the song (5 s per step; 15 s per step when you
  turn fast). OK jumps there; Power or 3 s without touching cancels.
- **OK tap**: play/pause, and the controls row appears with ▶‖ selected.
- **OK double tap**: the controls row appears and the music keeps playing (or
  stays paused). With the row, a preview or a rating open, a double tap
  closes it.
- **Controls row** (turn to choose, OK to press; it hides after 3 s): ◀◀
  (previous; restarts the song after 3 s), ▶‖, ▶▶, Shuffle/Repeat (each press:
  Off → Shuffle → Repeat All → Repeat One), Rating, Lyrics.
- **Lyrics**: the FLAC `LYRICS` tag; timed (LRC) lines follow the song. Turn
  to scroll, OK or Power to go back.
- **OK hold**: play/pause. **Power**: back to the menus.
- While music plays, an untouched menu comes back to Now Playing after 10 s
  (Settings › Display & Controls › Back to Now Playing).

## Audiobooks and podcasts

Put books in `/Audiobooks/<book>/` and shows in `/Podcasts/<show>/` at the top
of the card (one file per book works too). The Home rows are always there;
without the folders they say how to add them. Books and episodes stay out of
Music.

- Audiobooks lists your books ("3 chapters", "Chapter 2 of 12", "Finished");
  OK opens the book with **Resume** first, then its chapters.
- Podcasts lists your shows, then the episodes ("23:10 left", "Played").
- Every book and episode remembers its place (`/.echo/bookmarks.bin`, the 127
  most recent), even when you play music in between or switch off.
- In Now Playing, ◀◀ / ▶▶ jump 15 s back / 30 s forward (so do the side
  buttons on *Tracks*, and holding them with the screen off). Books always play
  in order. Playback speed cannot be changed.

## Extras

- **Games**: eleven games on the card plus Music Quiz (needs 5 songs). Quiz
  Italia and Parole in Giro are Italian-only and are listed only when the
  language is Italian. In a game, Power pauses, a second Power quits.
- **Sleep Timer**: Off, 15–120 min; the player switches off at the end.
- **Stopwatch**: turn to choose a button, OK presses it at once. **Start /
  Pause**; while running, **Lap** shows the last lap under the time; while
  paused, **Reset**. The time is shown in tenths and keeps running while you
  use other screens (it is lost when you switch off).

There is no clock or alarm: the Neo has no clock that survives switching off.

## Scratch

VOL+ and VOL− together (or Home › Scratch). The wheel is the record: scratch a
sample over your music or on its own. OK = motor on/off, OK twice = next
sample, OK held + wheel = Scratch volume, VOL+ = cut (held = mute), VOL− =
cue (held 1 s = leave), Power = leave. Samples are the WAV files in
`/.echo/scratch/`; `/.echo/scratch.txt` tunes the feel. If the module is
missing or from another build, the player says "Copy Neo support files to the
SD card".

## Settings

- **About**: songs, artists and albums (the same numbers the Music lists
  show), hours of music, version.
- **Playback**: Shuffle (Off / Songs / Albums), Repeat (Off / One / All),
  Volume Limit (turn to the highest volume you want, OK), ReplayGain (Off /
  Track / Album, from the files' tags).
- **Audio**: EQ (the classic preset list plus one Custom curve with OK to step
  through the bands), Gain (Low / High), Bluetooth, Gapless.
- **Display & Controls**: Brightness, Screen timeout, Dim before off, **Side
  buttons**, Start screen, Wheel lock (Off / 20 / 40 steps), Back to Now
  Playing (Off / 5 / 10 / 30 s).
  - Side buttons *Volume* (default): volume; screen off, hold = next/previous.
  - *Tracks*: next/previous song (in audiobooks: 30 s / 15 s jumps).
  - *Both*: tap = next/previous, hold = volume.
- **Power & Sleep**: Sleep Timer, Auto off (when paused), Bluetooth off (when
  not connected).
- **System**: USB mode (Storage / DAC), Rescan library (asks first: Cancel or
  Rescan library).
- **Language**: English or Italian (`/.echo/lingua-it.bin`). The player asks
  on the first start. Only the player's own words are translated: names of
  songs, albums, artists and genres are shown as they are on the card.

## The library

The player builds its library itself: on the first start with a card, and
after a USB Storage session when the music changed. Settings › System ›
Rescan library builds it again (it stops the music and takes a while on a big
card). With no card, or a card the player cannot read, Music says "Insert an
SD card with music". No computer tool is needed.

Formats: FLAC up to 24-bit/192 kHz, MP3, AAC-LC (`.m4a`), Opus and WAV.
Covers come from the art inside the files or a `cover`/`folder` image next to
them.

## USB

- **Storage** (default): the internal drive and the card appear on the
  computer. Eject both before unplugging, or the player warns that recent
  changes may be lost.
- **DAC**: Settings › System › USB mode › DAC, then plug in. On the computer,
  choose **ScratchPod** as the sound output (Windows may keep an older name it
  saw before). The player shows the format and its own DAC volume (VOL+ /
  VOL−). To go back to the player, **hold Power or OK for a second and let
  go**, or unplug. 44.1/48 kHz, 16/24-bit. DAC mode has not yet been
  confirmed on a Neo; set USB mode back to Storage if it does not work.

## Bluetooth headphones

Settings › Audio › Bluetooth: switch on, *Pair new device*, then pick the
headphones; saved devices reconnect from the list or from Home › Headphones.
The headphones' keys work: play/pause, next/previous, and volume (3 steps per
click). Plugging in wired headphones turns Bluetooth off.

## Known limits

- No clock or alarm, no audiobook speed, lyrics only from FLAC tags.
- Ratings follow the file's path and stop at 1,024 songs.
- About does not show the card's capacity or free space.
- USB DAC is not yet confirmed on a Neo.
