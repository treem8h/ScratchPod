#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
GAME="$ROOT/src/games/dash"
WORK="${GAMES_HOST_BUILD:-$ROOT/build}/games-host/dash/bot"
ART="${1:-}"
if [ -n "$ART" ]; then
    /usr/bin/python3 "$GAME/tools/make_data.py" --art "$ART" --output "$GAME/dash_data.c"
fi
rm -rf "$WORK"
mkdir -p "$WORK/card/.echo/games/dash" "$WORK/out"
cc -std=c11 -O1 -I"$ROOT/platform/device/games/runtime/include" -I"$ROOT/platform/device/games/runtime" \
    -I"$ROOT/tools/games" -I"$GAME" -I"$ROOT/src/gfx/include" -I"$ROOT/src/core/include" -I"$ROOT/src/fonts/include" \
    "$ROOT/platform/device/games/runtime/gs_core.c" "$ROOT/tools/games/gs_host.c" "$ROOT/src/gfx/color.c" \
    "$ROOT/src/gfx/font.c" "$ROOT/src/core/utf8.c" "$ROOT/src/fonts/fonts.c" "$GAME"/*.c "$GAME/tools/dash_bot.c" \
    -lz -o "$WORK/dash_bot"
"$WORK/dash_bot" "$WORK/card" "$WORK/out" "$GAME/preview.txt"
