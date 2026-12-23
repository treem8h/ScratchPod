#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
if [ $# -ne 2 ]; then
    echo "usage: tools/new_game.sh <id> \"<Title>\"" >&2
    echo "  id: 2-11 characters, lowercase letters, digits and _, starting with a letter" >&2
    echo "  Title: up to 19 ASCII characters, shown in Extras > Games" >&2
    exit 2
fi
ID="$1"
TITLE="$2"
if ! [[ "$ID" =~ ^[a-z][a-z0-9_]{1,10}$ ]]; then
    echo "bad id '$ID': use 2-11 lowercase letters, digits or _, starting with a letter" >&2
    exit 1
fi
if [ ${#TITLE} -lt 1 ] || [ ${#TITLE} -gt 19 ] || ! [[ "$TITLE" =~ ^[\ -~]+$ ]] || [[ "$TITLE" == *\"* ]] || [[ "$TITLE" == *\\* ]]; then
    echo "bad title '$TITLE': use 1-19 printable ASCII characters without quotes or backslashes" >&2
    exit 1
fi
for path in "src/games/$ID" "platform/device/games/${ID}_module.c" "tests/games/test_$ID.c"; do
    if [ -e "$ROOT/$path" ]; then
        echo "$path already exists" >&2
        exit 1
    fi
done
TYPE="$(echo "${ID:0:1}" | tr a-z A-Z)${ID:1}"
export ID TITLE TYPE
rewrite() {
    perl -pe 's/Hello Game/$ENV{TITLE}/g; s/\bHello\b/$ENV{TYPE}/g; s/\bhello\b/$ENV{ID}/g; s/\bhello_game\b/$ENV{ID}_game/g; s/hello\.h/$ENV{ID}.h/g; s/test_hello/test_$ENV{ID}/g; s/gs-test-hello/gs-test-$ENV{ID}/g; s/hello\.gif/$ENV{ID}.gif/g' "$1" > "$2"
}
mkdir -p "$ROOT/src/games/$ID"
rewrite "$ROOT/src/games/hello/hello.c" "$ROOT/src/games/$ID/$ID.c"
rewrite "$ROOT/src/games/hello/hello.h" "$ROOT/src/games/$ID/$ID.h"
rewrite "$ROOT/src/games/hello/preview.txt" "$ROOT/src/games/$ID/preview.txt"
rewrite "$ROOT/platform/device/games/hello_module.c" "$ROOT/platform/device/games/${ID}_module.c"
rewrite "$ROOT/tests/games/test_hello.c" "$ROOT/tests/games/test_$ID.c"
echo "created:"
echo "  src/games/$ID/$ID.c            game code (start, frame, redraw, leave)"
echo "  src/games/$ID/$ID.h"
echo "  src/games/$ID/preview.txt      input script for the GIF/PNG preview"
echo "  platform/device/games/${ID}_module.c   module header: id, title, version"
echo "  tests/games/test_$ID.c         host tests"
echo "next:"
echo "  tools/games/build_host.sh $ID [preview folder]   test + preview on the Mac"
echo "  tools/build-neopod-macos.sh                      device build -> build/neo/pkg/sd-card/.echo/games/$ID.bin"
