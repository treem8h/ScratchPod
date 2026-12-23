#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
if [ $# -lt 1 ]; then
    echo "usage: tools/games/build_host.sh <id|all> [preview folder]" >&2
    exit 2
fi
if [ "$1" = "all" ]; then
    for dir in "$ROOT"/src/games/*/; do
        "$0" "$(basename "$dir")" ${2:+"$2/$(basename "$dir")"}
    done
    "$0" runtime
    exit 0
fi
if [ "$1" = "runtime" ]; then
    # runtime checks (tests/games/test_runtime.c), hosted by Hello Game
    set -- hello
    RUNTIME_ONLY=1
fi
ID="$1"
GAME="$ROOT/src/games/$ID"
HOST_ROOT="${GAMES_HOST_BUILD:-$ROOT/build}"   # set to put host builds elsewhere (e.g. an external disk)
BUILD="$HOST_ROOT/games-host/$ID"
OUT="${2:-$HOST_ROOT/games-preview/$ID}"
[ -d "$GAME" ] || { echo "no game at $GAME" >&2; exit 1; }
mkdir -p "$BUILD" "$OUT"
FLAGS="-std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual -Wpointer-arith -Wundef -Wvla -Wdouble-promotion -Wimplicit-fallthrough -fsanitize=address,undefined -fno-sanitize-recover=all"
INCLUDES=(-I"$ROOT/platform/device/games/runtime/include" -I"$ROOT/platform/device/games/runtime" -I"$ROOT/tools/games" -I"$GAME" -I"$ROOT/src/gfx/include" -I"$ROOT/src/core/include" -I"$ROOT/src/fonts/include" -I"$ROOT/tests/support")
COMMON=("$ROOT/platform/device/games/runtime/gs_core.c" "$ROOT/tools/games/gs_host.c" "$ROOT/src/gfx/color.c" "$ROOT/src/gfx/font.c" "$ROOT/src/core/utf8.c" "$ROOT/src/fonts/fonts.c")
if [ -n "${RUNTIME_ONLY:-}" ]; then
    cc $FLAGS "${INCLUDES[@]}" "${COMMON[@]}" "$GAME"/*.c "$ROOT/tests/support/check.c" "$ROOT/tests/games/test_runtime.c" -lz -o "$BUILD/test_runtime"
    "$BUILD/test_runtime"
    exit 0
fi
SOURCES=("$GAME"/*.c)
cc $FLAGS "${INCLUDES[@]}" -DGS_HOST_GAME="${ID}_game" -DGS_HOST_ID="\"$ID\"" "${COMMON[@]}" "${SOURCES[@]}" "$ROOT/tools/games/gs_preview.c" -lz -o "$BUILD/preview_$ID"
if [ -f "$ROOT/tests/games/test_$ID.c" ]; then
    cc $FLAGS "${INCLUDES[@]}" "${COMMON[@]}" "${SOURCES[@]}" "$ROOT/tests/support/check.c" "$ROOT/tests/games/test_$ID.c" -lz -o "$BUILD/test_$ID"
    "$BUILD/test_$ID"
fi
if [ -f "$GAME/preview.txt" ]; then
    CARD="$BUILD/card"
    rm -rf "$CARD"
    mkdir -p "$CARD/.echo/games/$ID"
    [ -d "$GAME/sd" ] && cp -R "$GAME/sd/." "$CARD/.echo/games/$ID/"
    "$BUILD/preview_$ID" "$GAME/preview.txt" "$OUT" "$CARD"
fi
