#!/bin/bash
# Re-runs every game data generator whose inputs live in the repo on a copy of
# the game folder and fails if the committed output differs (stale data would
# otherwise ship silently). Generators that need an outside art pack or word
# list are listed in docs/game-sdk.md and are run by hand.
#   tools/games/check_data.sh [scratch folder]      (default build/games-data)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${1:-$ROOT/build/games-data}"
PY=/usr/bin/python3
# id:generator (relative to src/games/<id>)
STEPS=(
    "quiz:pack_domande.py"
    "snake:make_layouts.py"
    "maze:make_data.py"
    "soli:make_art.py"
)
rm -rf "$WORK"
mkdir -p "$WORK"
status=0
for step in "${STEPS[@]}"; do
    id="${step%%:*}"
    script="${step#*:}"
    [ -f "$ROOT/src/games/$id/$script" ] || continue
    cp -R "$ROOT/src/games/$id" "$WORK/$id"
    if ! "$PY" "$WORK/$id/$script" > "$WORK/$id.log" 2>&1; then
        echo "games data: $id/$script failed, see $WORK/$id.log" >&2
        status=1
        continue
    fi
    if diff -rq -x __pycache__ "$ROOT/src/games/$id" "$WORK/$id" > "$WORK/$id.diff"; then
        echo "games data: $id up to date ($script)"
    else
        echo "games data: $id is stale, run $PY src/games/$id/$script and commit:" >&2
        cat "$WORK/$id.diff" >&2
        status=1
    fi
done
exit $status
