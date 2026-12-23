#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
if [ $# -ne 1 ]; then
    echo "usage: src/games/golf/art/import.sh <games-art/minigolf/png folder>" >&2
    exit 2
fi
ART="$1"
/usr/bin/python3 - "$ART" "$HERE" <<'PY'
import sys
from PIL import Image
art, out = sys.argv[1], sys.argv[2]
felt = {(34, 124, 70), (38, 134, 76), (30, 114, 64)}
copies = {
    "sprites/ball_0": "ball", "sprites/flag_0": "flag", "obstacles/bumper_0": "bumper",
    "obstacles/bumper_1": "bumper_hit", "obstacles/fader_cap_h": "cap_h", "obstacles/fader_cap_v": "cap_v",
    "tiles/cup": "cup", "tiles/tee": "tee", "ui/word_logo1": "logo_minigolf", "ui/word_logo2": "logo_dj",
}
for source, name in copies.items():
    image = Image.open(f"{art}/{source}.png").convert("RGBA")
    if name in ("cup", "tee"):
        image.putdata([(r, g, b, 0) if (r, g, b) in felt else (r, g, b, a) for r, g, b, a in image.getdata()])
    image.save(f"{out}/{name}.png")
PY
cd "$HERE"
/usr/bin/python3 "$ROOT/tools/games/png_sprite.py" ball.png flag.png bumper.png bumper_hit.png cap_h.png cap_v.png \
    cup.png tee.png logo_minigolf.png logo_dj.png --output "$HERE/../golf_sprites.h"
