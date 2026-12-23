#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/build/game-host}"
mkdir -p "$OUT"
FLAGS="-std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual -Wpointer-arith -Wundef -Wvla -Wdouble-promotion -Wimplicit-fallthrough -fsanitize=address,undefined -fno-sanitize-recover=all"
INCLUDES="-I$ROOT/src/game -I$ROOT/src/game/include -I$ROOT/src/gfx/include -I$ROOT/src/core/include -I$ROOT/src/fonts/include -I$ROOT/tests/support"
SOURCES="$ROOT/src/game/gc_path.c $ROOT/src/game/gc_chain.c $ROOT/src/game/gc_game.c $ROOT/src/game/gc_draw.c $ROOT/src/game/gc_assets.c $ROOT/src/game/gc_sound.c $ROOT/src/game/gc_levels.c $ROOT/src/gfx/canvas.c $ROOT/src/gfx/color.c $ROOT/src/gfx/font.c $ROOT/src/gfx/rect.c $ROOT/src/gfx/text.c $ROOT/src/core/random.c $ROOT/src/core/utf8.c $ROOT/src/core/lang.c $ROOT/src/fonts/fonts.c"
cc $FLAGS $INCLUDES $SOURCES "$ROOT/tools/game_preview.c" -o "$OUT/game_preview"
cc $FLAGS $INCLUDES $SOURCES "$ROOT/tests/support/check.c" "$ROOT/tests/game/test_game.c" -o "$OUT/test_game"
