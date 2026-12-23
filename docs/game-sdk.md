# Game SDK

Games are separate modules on the microSD card. The firmware only lists and
loads them; adding a game never touches the firmware.

```
src/games/<id>/<id>.c, <id>.h      the game (portable C, includes only "gs.h")
src/games/<id>/preview.txt         input script for the Mac preview
src/games/<id>/sd/                 optional files copied to /.echo/games/<id>/
platform/device/games/<id>_module.c   one line: GS_MODULE(id, title, version, game)
tests/games/test_<id>.c            host tests
platform/device/games/runtime/     the runtime every game links (do not edit for one game)
tools/games/                       host harness, preview, PNG-to-sprite converter
```

## Add a game in 5 steps

1. `tools/new_game.sh <id> "<Title>"`: copies Hello Game into the files above.
   `id` is 2-11 characters `[a-z0-9_]`, starting with a letter; the title is
   at most 19 ASCII characters.
2. Write the game in `src/games/<id>/<id>.c` (`start`, `frame`, `redraw`,
   `leave`). Sprites: `/usr/bin/python3 tools/games/png_sprite.py a.png b.png
   --output src/games/<id>/sprites.h`.
3. Write tests in `tests/games/test_<id>.c` and an input script in
   `src/games/<id>/preview.txt`.
4. `tools/games/build_host.sh <id> [folder]`: builds with sanitizers, runs the
   tests, plays the script and writes `<id>.gif`, the script's PNGs and
   `last.png` to the folder (default `build/games-preview/<id>/`).
5. `tools/build-neopod-macos.sh`: builds the firmware and every game into
   `build/neo/pkg/sd-card/.echo/games/<id>.bin` (plus `games/<id>/`), and
   prints each game's size against the 73,728-byte window.

Only these files belong to a game, so many games can be written in parallel
without conflicts. `tools/games/build_host.sh all` checks every game and then
runs the runtime's own checks (`tests/games/test_runtime.c`, also on its own
with `tools/games/build_host.sh runtime`). Set `GAMES_HOST_BUILD=<folder>` to
put host builds and previews outside `build/` (and `NEO_BUILD=<folder>` for
the device build), e.g. on an external disk.

Hello Game (`src/games/hello`) is the template `tools/new_game.sh` copies. It
is built and tested on the Mac like any game but is not built for the device,
so it is not in the package or the Games menu (CMake `ECHO_GAME_TEMPLATES`,
`-DECHO_BUILD_TEMPLATE_GAMES=ON` builds it anyway, for trying the SDK on the
player).

## Game data steps

Some games keep generated tables or card files in the repo next to the
generator. `tools/games/check_data.sh` re-runs every generator whose inputs
are in the repo on a copy of the game folder and fails if the committed output
is stale; `tools/build-neopod-macos.sh` runs it before building, so stale data
cannot ship. After editing the input, run the generator and commit both.

| Game | Generator | Input | Output | In the build |
| --- | --- | --- | --- | --- |
| Quiz Italia | `src/games/quiz/pack_domande.py` | `domande.json` | `sd/domande.bin` | checked |
| Cable Snake | `src/games/snake/make_layouts.py` | the script | `layouts.h`, `layouts.txt` | checked |
| Note Runner | `src/games/maze/make_data.py` | `art/`, the script | `maze_data.h` | checked |
| Solitario | `src/games/soli/make_art.py` | `art/` | `art.h` | checked |
| Parole in Giro | `src/games/parole/make_data.py --source <paroleitaliane>` | napolux/paroleitaliane at the pinned commit (download), `art/` | `sd/parole.bin`, `seeds.bin`, `tiles.bin` | by hand |
| Crate Breaker | `src/games/brick/make_art.py <art pack> --header sprites.h --backgrounds sd/bg.bin` | outside art pack | `sprites.h`, `sd/bg.bin` | by hand |
| Vinyl Dash | `src/games/dash/tools/make_data.py --art <pack> --output src/games/dash/dash_data.c` | outside art pack (levels are in the script) | `dash_data.c` | by hand |
| Minigolf DJ | `src/games/golf/art/import.sh <pack>`, then `png_sprite.py` | outside art pack | `art/*.png`, `golf_sprites.h` | by hand |
| Crate Drop | `tools/games/png_sprite.py` | `art/*.png` | `sprites.h` | by hand |
| Groove Chain | `tools/game_assets.py` | `assets/game/` | `/.echo/games/groove/assets.bin` | built |

All generators need `/usr/bin/python3` (it has Pillow on macOS). Files in
`src/games/<id>/sd/` are copied to `/.echo/games/<id>/` by the build.

## On the card

```
/.echo/games/<id>.bin         the module (magic EGAM), tied to one firmware build
/.echo/games/<id>/            the game's files: shipped assets and its saves
/.echo/games/<id>/folder.txt  written by the build so the folder always exists
```

Extras > Games lists Music Quiz and every `*.bin` in `/.echo/games/`, sorted
by title (case-insensitive), up to 20 games. A file whose header is not an
SDK header is listed by its file name. If `/.echo/games/` has no modules the
old `/.echo/neo_game.bin` is listed instead. Choosing a game that cannot run
shows:

| Message | Meaning |
| --- | --- |
| Game file is damaged | wrong magic, size or CRC, or larger than 72 KB |
| Game is from another build | built for another firmware: copy `.echo/games` from the same package as the IMG |
| Game file not found | the file went away since the list was read |

Every firmware build changes the fingerprint, so copy `.echo/games/` with
every new IMG, as with `neo_scratch.bin`.

### Module header

The packer (`tools/build_neo_image.py --games`) writes the first 16 bytes; the
rest is `GsModuleInfo` from `gs_module.h`.

| Offset | Field |
| --- | --- |
| 0x00 | `EGAM` |
| 0x04 | file size |
| 0x08 | CRC-32 of bytes 0x10 to the end |
| 0x0C | firmware fingerprint (CRC-32 of the firmware code) |
| 0x10 | entry: `open`, `raw`, `take_exit` (the same table Scratch uses) |
| 0x1C | SDK ABI (`GS_ABI` = 1), u16 |
| 0x1E | game version, u16 |
| 0x20 | title, 20 bytes, NUL-terminated |
| 0x34 | id, 12 bytes, NUL-terminated |
| 0x40 | pointer to the `GsGame` table |

## Memory

Each game loads at `0x0308D000`-`0x0309F000` (73,728 bytes for code, constants
and zeroed globals), the same window as Scratch and the old Groove Chain; only
one module is loaded at a time. The runtime takes about 5 KB of code and 8.4 KB
of RAM (mostly the drawing buffer); Hello Game is 14.8 KB in all, so a game
has about 58 KB for its own code, tables and state. The build prints each
game's total.

- Globals are zero when the game opens (the runtime clears `.bss`).
- No initialised writable globals: the link fails on any `.data`. Make tables
  `const`, and set state in `start()`.
- Games call firmware functions directly (linked against `echo_device.elf`),
  which is why a module only runs on the build it was made with. Use only
  `gs.h`; the firmware's own headers are not a stable interface.
- No `malloc`, no `printf`, no floating point needed (the CPU is a Cortex-M3
  without an FPU; floats work but are slow).
- The stack is shared with the firmware: keep large arrays global, not local.

## API (`platform/device/games/runtime/include/gs.h`)

Screen: 240 x 320, RGB565 (`GsColor`, `GS_RGB(r, g, b)`).

### The game table

```c
const GsGame my_game = {
    .fps = 30,              // frame rate, 0 = 30; frames are fixed-rate
    .background = GS_RGB(0, 0, 0),  // shown while the screen slides in
    .start = start,         // once, after loading: read saves, set state
    .frame = frame,         // every frame: logic and drawing
    .redraw = redraw,       // paint the whole screen from the state
    .leave = leave,         // optional: before quitting and when the screen sleeps; save here
    .power = NULL,          // optional: own Power handling (see below)
    .sample = NULL,         // optional: own 44.1 kHz synth instead of gs_blip voices
    .slide = NULL,          // optional: paint the firmware's slide-in canvas
};
```

`start` runs before the first frame. The runtime calls `redraw` before the
first three frames after the screen settles, after waking and after the pause
menu closes; call `gs_redraw()` to ask for one yourself (for example when the
mode changes). `frame` then only needs to draw what changed.

### Input

`frame` receives a `GsInput`:

| Field | Meaning |
| --- | --- |
| `wheel` | wheel detents since the last frame, positive = clockwise |
| `down` | buttons held now (`GS_BTN_OK`, `GS_BTN_UP` = VOL+, `GS_BTN_DOWN` = VOL-) |
| `pressed` | buttons that went down since the last frame |
| `released` | buttons that went up since the last frame (a tap shorter than a frame sets both) |
| `held` | set once, in the frame where a button has been down for `GS_HOLD_MS` (500 ms) |
| `frame` | frame number, from 1 |

Power never reaches `frame`: a tap of Power opens the pause menu, a hold is
still the firmware's sleep/power-off. VOL+ and VOL- do not change the volume
inside a game.

### Drawing

The display keeps its pixels, so there is no frame buffer: every call writes
to the panel at once, clipped to the screen. Draw only what changed (erase the
old position, draw the new one). To move things without flicker, compose them
in an off-screen box and send it in one write:

```c
if (gs_begin(x, y, w, h, BACKGROUND)) {   // w * h <= GS_BOX_PIXELS (4096)
    gs_disc(cx, cy, 6, WHITE);            // everything is drawn into the box
    gs_text(x, y, "12", GS_FONT_SMALL, WHITE, GS_NONE);  // GS_NONE: blended over the box
    gs_end();                             // one display write
}
```

| Call | |
| --- | --- |
| `gs_clear(color)`, `gs_fill(x, y, w, h, color)`, `gs_pixel` | rectangles |
| `gs_line(x0, y0, x1, y1, color)` | 1-pixel line |
| `gs_circle(cx, cy, r, color)`, `gs_disc(cx, cy, r, color)` | outline, filled |
| `gs_sprite(&sprite, x, y)` | RGB565 sprite; `mask` = 1 bit per pixel, MSB first, rows padded to bytes, NULL = opaque. Masked pixels keep what is on the screen. |
| `gs_blit(x, y, w, h, pixels)` | opaque rectangle of pixels |
| `gs_text(x, y, text, font, color, bg)` | top-left at x, y; returns the width. Outside a box the text rectangle is filled with `bg` (`GS_NONE` = the game's `background`). UTF-8. |
| `gs_text_center(y, ...)` | centred on the screen, or on the box inside `gs_begin` |
| `gs_text_width`, `gs_text_height` | |
| `gs_begin(x, y, w, h, bg)` / `gs_end()` | compose into a box; `bg` = `GS_NONE` leaves the box undefined |
| `gs_buffer()` | the 4096-pixel buffer: scratch space for your own renderer outside a box (send it with `gs_blit`), or the open box itself inside `gs_begin` (see below) |
| `gs_box_area(&x, &y, &w, &h)` | the open box after clipping to the screen; false when no box is open |

Writing into an open box directly is supported: between `gs_begin` and
`gs_end`, `gs_buffer()` is the box, row-major with a stride of the box width,
so pixel (x, y) is `gs_buffer()[(y - by) * bw + (x - bx)]`. Fill it with your
own renderer (tiles, backgrounds) and then call `gs_text`, `gs_sprite` and the
other drawing calls on top, in any order; `gs_end` sends the result. `bx, by,
bw, bh` are the `gs_begin` arguments when the box lies on screen; a box that
sticks out is clipped, so either keep boxes on screen or read the real area
with `gs_box_area`. Crate Breaker, Note Runner and Vinyl Dash render this way.

Fonts: `GS_FONT_SMALL` (Inter 12, the menu font), `GS_FONT_BIG` (Inter
SemiBold 16, the title font), and blocky scaled copies `GS_FONT_SMALL_2X`,
`GS_FONT_BIG_2X`, `GS_FONT_BIG_3X`.

### Time and random numbers

`gs_frame()` and `gs_ms()` count game time (frames, and frames converted to
ms); they stop while paused or asleep. `gs_rand()`, `gs_rand_below(n)`,
`gs_seed(seed)`: xorshift32, seeded from the clock on the device and with a
fixed seed on the Mac, so previews and tests repeat exactly.

### Sound

`gs_blip(hertz, ms, wave, slide, volume)`: a short tone on one of 4 voices
(`GS_WAVE_SQUARE`, `GS_WAVE_TRIANGLE`, `GS_WAVE_NOISE`; `slide` bends the
pitch, `volume` 0-100). It is mixed into the audio output through the Scratch
mixer, over the music or over silence when nothing plays. `gs_sound_enable`,
`gs_sound_enabled` mute it. A game can replace the voices with its own
synthesizer in `GsGame.sample` (Groove Chain does).

### Files

Paths are relative to `/.echo/games/<id>/`; names are plain file names (no
folders), at most `GS_NAME_MAX` characters, ASCII without `"*/:<>?\|`.

| Call | |
| --- | --- |
| `gs_file_size(name)` | size, 0 when missing |
| `gs_read(name, offset, buffer, length)` | false when missing or short |
| `gs_write(name, bytes, length)` | creates the file when missing, then writes from offset 0 |
| `gs_read_path(path, ...)` | read any absolute path (old file locations) |

Card writes go through the firmware's `hal_file_reserve` + `hal_file_write`:

- The firmware **can create files and folders**: `hal_file_reserve` walks the
  path, creates every missing folder and the file (FAT32 and exFAT) and
  zero-fills its first 4 KB. Files never grow: a file keeps the size it was
  created with, so write the same fixed length every time (a `struct` with a
  magic number is easiest). `gs_write` fails if an existing file is shorter.
- The build still writes `/.echo/games/<id>/folder.txt`, so the game's folder
  already exists on the card and only the file has to be created, the same
  operation the firmware uses for its own files in `/.echo` on a new card.
- If file creation turns out to fail on a card, ship a placeholder instead:
  put a zero-filled file of the final size in `src/games/<id>/sd/` (it is
  copied to the package). Treat all-zero data as "no save" (check a magic
  number), and remember that copying the package again resets it.
- Write in `leave` or between rounds, not every frame: each write is a card
  operation of a few milliseconds.

### Pause, quit, sleep

- Power tap: the runtime shows its pause panel ("OK: resume, Power: quit")
  and stops calling `frame`. OK resumes (then `redraw`); Power again calls
  `leave` and returns to the Games menu.
- `gs_pause()` opens the same panel from the game; `gs_paused()` tells if it
  is open.
- `gs_quit()`: leave the game. It takes effect on the next button or wheel
  event, normally the release of the button that chose "Quit".
- A game with its own pause menu sets `GsGame.power`: it is called on each
  Power tap and returns true to quit now (Groove Chain does this).
- When the screen goes dark the runtime calls `leave`, opens the pause panel
  (unless the game has `power`) and stops frames. On wake it waits for the
  first key if the Wheel lock setting is on, then calls `redraw`.

## Mac harness (`tools/games/gs_host.h`)

`tools/games/build_host.sh <id>` compiles the game with the real runtime
(`gs_core.c`), the firmware's fonts and a host port that keeps a 240 x 320
frame buffer and maps `/.echo/...` to a card folder (`build/games-host/<id>/card`,
refilled from `src/games/<id>/sd/` on every run). Tests use:

```c
gs_host_open(&my_game, "my", card_folder);   // fixed seed, frame 0
gs_host_frames(n);                            // run n frames
gs_host_key(GS_BTN_OK, true); gs_host_tap(GS_BTN_OK); gs_host_wheel(+3);
gs_host_power(); gs_host_sleep(); gs_host_wake(); gs_host_quit();
gs_host_pixel(x, y); gs_host_screen(); gs_host_stats().frame_pixels;
gs_host_png(path); gs_host_gif_begin(path, every); gs_host_gif_end();
```

Writes outside the screen abort the test. `frame_pixels` (pixels written in the
last frame) shows whether a game redraws more than it needs.

### Preview scripts

One command per line; only `wait` advances time.

```
gif <file> [every]   start recording a GIF (every Nth frame, default 2)
gif stop
wait <frames>
tap ok|up|down       press, 2 frames, release
hold ok|up|down <frames>
press <button> / release <button>
wheel <counts>       +clockwise, delivered in the next frame
power                Power tap
sleep / wake
png <file>
# anything            ignored
```

The preview always writes `last.png` at the end.

## Groove Chain

Groove Chain is `platform/device/games/groove_module.c` on top of the same
runtime (its code stays in `src/game/`). It renders through its own dirty-tile
renderer into `gs_buffer()`, keeps its own pause menu (`power`) and synth
(`sample`), and reads `/.echo/games/groove/assets.bin` and `save.bin`, falling
back to the old `/.echo/game/` files.
