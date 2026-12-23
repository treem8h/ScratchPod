#!/bin/bash
# Assembles a ScratchPod release folder and ZIP from a finished build.
#   tools/package-scratchpod.sh <build pkg folder> <output parent folder> <NeoPod-v1.8.2.zip> [name]
# <build pkg folder> is what tools/build-neopod-macos.sh writes ($NEO_BUILD/pkg).
# The Windows flasher flash-neo.exe is not kept in git: it is taken unchanged
# from NeoPod's v1.8.2 package, together with the exact sources it was built
# from (flasher-exe-source/, for the LGPL/GPL source offer).
# Writes <output parent>/<name>/ and <output parent>/<name>.zip.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PKG="$1"
PARENT="$2"
NEOPOD_ZIP="$3"
NAME="${4:-ScratchPod-1.0}"
OUT="$PARENT/$NAME"
IMAGE="$(cd "$PKG" && ls DP3_V*.IMG)"
[ "$(echo "$IMAGE" | wc -l)" -eq 1 ] || { echo "expected one image in $PKG" >&2; exit 1; }
[ -f "$NEOPOD_ZIP" ] || { echo "missing $NEOPOD_ZIP" >&2; exit 1; }
rm -rf "$OUT" "$PARENT/$NAME.zip"
mkdir -p "$OUT"
cp "$PKG/$IMAGE" "$PKG/SHA256SUMS.txt" "$OUT/"
cp -R "$PKG/sd-card" "$OUT/sd-card"
cp "$ROOT/flash-neo.py" "$ROOT/flash_neo_gui.py" "$OUT/"
unzip -q -j "$NEOPOD_ZIP" flash-neo.exe -d "$OUT"
mkdir -p "$OUT/flasher-exe-source/tools"
unzip -q -j "$NEOPOD_ZIP" flash-neo.py flash_neo_gui.py -d "$OUT/flasher-exe-source"
unzip -q -j "$NEOPOD_ZIP" tools/build_flash_neo.py tools/requirements-flasher.txt -d "$OUT/flasher-exe-source/tools"
cat > "$OUT/flasher-exe-source/README.txt" <<'TXT'
flash-neo.exe is NeoPod's Windows flasher, unchanged from the NeoPod v1.8.2
package (https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware).
This folder holds the exact sources it was built from: the flashing engine
(flash-neo.py), the GUI (flash_neo_gui.py), the build script and the pinned
requirements. See licenses/FLASHER-THIRD-PARTY.txt for the bundled Qt/PySide,
Python and PyInstaller components and how to rebuild with modified libraries.
The flash-neo.py and flash_neo_gui.py next to this folder are the newer
versions from the ScratchPod repository (they add macOS support) and are
the ones to use from the command line.
TXT
cp "$ROOT/README.md" "$ROOT/README.it.md" "$ROOT/docs/install/INSTALL.txt" \
    "$ROOT/docs/install/INSTALL.it.txt" "$ROOT/LICENSE" "$ROOT/NOTICE" \
    "$ROOT/THIRD-PARTY-NOTICES.md" "$ROOT/CREDITS.md" "$ROOT/CHANGELOG.md" "$OUT/"
mkdir -p "$OUT/licenses"
cp "$ROOT"/licenses/*.txt "$OUT/licenses/"
cp "$ROOT/assets/fonts/inter/OFL.txt" "$OUT/licenses/Inter-OFL.txt"
cp "$ROOT/third_party/libmad/COPYING" "$OUT/licenses/libmad-COPYING.txt"
cp "$ROOT/third_party/libmad/COPYRIGHT" "$OUT/licenses/libmad-COPYRIGHT.txt"
cp "$ROOT/src/games/parole/NOTICE" "$OUT/licenses/paroleitaliane-NOTICE.txt"
cp "$ROOT/assets/scratch/NOTICE.txt" "$OUT/licenses/scratch-samples-NOTICE.txt"
find "$OUT" \( -name .DS_Store -o -name '._*' \) -delete
(cd "$OUT" && shasum -a 256 flash-neo.py flash_neo_gui.py flash-neo.exe > FLASHER-SHA256SUMS.txt)
# The flasher reads SHA256SUMS.txt by file name, so names there must be unique.
(cd "$OUT" && awk '{n=$2; sub(".*/", "", n); if (seen[n]++) {print "duplicate " n; exit 1}}' SHA256SUMS.txt)
(cd "$OUT" && find . -type f ! -name SHA256SUMS-FULL.txt | sed 's#^\./##' | LC_ALL=C sort \
    | tr '\n' '\0' | xargs -0 shasum -a 256 > SHA256SUMS-FULL.txt)
(cd "$OUT" && shasum -a 256 -c --quiet SHA256SUMS.txt && shasum -a 256 -c --quiet SHA256SUMS-FULL.txt)
(cd "$PARENT" && COPYFILE_DISABLE=1 zip -q -r -X "$NAME.zip" "$NAME")
shasum -a 256 "$PARENT/$NAME.zip"
