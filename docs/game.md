# Groove Chain

Groove Chain is a chain-shooter built as a game module on the game SDK (see
`game-sdk.md`). It opens from Extras > Games.

## Files on the microSD

- `/.echo/games/groove.bin`: the module. It is tied to one firmware build (the
  same fingerprint check as `neo_scratch.bin`), so copy it with every new IMG.
  The old `/.echo/neo_game.bin` is only listed when `/.echo/games/` holds no
  modules; delete it after copying the new folder.
- `/.echo/games/groove/assets.bin`: artwork and the 12 levels (the old
  `/.echo/game/assets.bin` is still read when the new one is missing). Without
  it the game draws its own discs and grooves and uses the built-in copy of
  the levels.
- `/.echo/games/groove/save.bin`: best score, unlocked levels, sound on or
  off. The game creates it; the first time it reads the old
  `/.echo/game/save.bin`.

## Memory

Scratch and every game load at `0x0308D000`-`0x0309F000`, the top of High RAM
(`0x0307A000`-`0x0309EFFF`, see `hardware.md`). Only one is loaded at a time;
opening the other reloads it from the card. The firmware's `.high_ram`
section must end below `0x0308D000` (checked in `echo_device.ld`), and
`games/runtime/game_module.ld` checks that a game's code and `.bss` end by
`0x0309F000`.

## Building the assets

`tools/build-neopod-macos.sh` packs `assets.bin` into
`build/neo/pkg/sd-card/.echo/games/groove/` from `GAME_ART`, which defaults to
`assets/game` in this repository (`levels.json` plus `png/`). It needs the
macOS `/usr/bin/python3`, which has Pillow. To rebuild that folder from the
artist's two level packs:

```
python3 tools/game_final_levels.py --assets <game-assets> --output assets/game
/usr/bin/python3 tools/game_assets.py --levels assets/game/levels.json --emit-c src/game/gc_levels.c
```

The second command refreshes the built-in copy of the levels.

## Host build

`tools/game_host.sh` builds `build/game-host/test_game` and
`build/game-host/game_preview`, which plays the game with a simple bot and
writes PPM frames, checking every frame drawn from changed rectangles against
a full redraw.

## Aiming

The wheel sets the arm's angle by position: `GC_WHEEL_COUNTS_PER_TURN` (40)
wheel counts turn the arm once, so one turn of the wheel is one turn of the
arm. A lone click after 0.4 s of rest moves half a step for fine aim, and a
spin of 30 or more clicks a second moves 1.25 steps per click. The drawn arm
eases toward the aim in two or three 60 Hz steps; shots and the guide use the
aim itself. Pause > Aim switches between 1:1 and Fast (two arm turns per
wheel turn).

Pause > Aim guide draws a dotted line along the aim: Off, Short (about 60 px
past the arm, the default) or Full (to the first disc or the screen edge).
The LASER power-up always shows the full line. Both settings are kept in
`save.bin` (byte 12 = save version 2, 13 = guide, 14 = aim); a version 1 save
still loads, with the defaults.
