#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="${1:-200}"
BUILD="${NEO_BUILD:-$ROOT/build/neo}"
OUT="$BUILD/pkg"
DEVICE="$BUILD/platform/device"
# ARM_TOOLCHAIN: folder of Arm GNU Toolchain 15.2.Rel1 (the one holding bin/).
# Without it, arm-none-eabi-gcc must already be on PATH. Other compiler
# versions build too, but only 15.2.Rel1 reproduces the released image.
if [ -n "${ARM_TOOLCHAIN:-}" ]; then
    if [ ! -x "$ARM_TOOLCHAIN/bin/arm-none-eabi-gcc" ]; then
        echo "arm-none-eabi-gcc not found in $ARM_TOOLCHAIN/bin" >&2
        exit 1
    fi
    export PATH="$ARM_TOOLCHAIN/bin:$PATH"
elif ! command -v arm-none-eabi-gcc > /dev/null; then
    echo "arm-none-eabi-gcc not found: install Arm GNU Toolchain 15.2.Rel1 and set ARM_TOOLCHAIN" >&2
    exit 1
fi
"$ROOT/tools/games/check_data.sh" "$BUILD/games-data"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/arm-none-eabi.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-O2 -DECHO_BOARD=neo \
    -DECHO_BUILD_SIM=OFF -DECHO_BUILD_TESTS=OFF -DECHO_BUILD_DEVICE=ON -DECHO_RELEASE=ON \
    -DECHO_JACK_DIAGNOSTICS=OFF
rm -f "$DEVICE"/games/echo_game_*.elf
cmake --build "$BUILD" --target echo_device echo_rescan_overlay echo_core1 echo_core1_mp3 \
    echo_core1_aac echo_core1_opus echo_scratch_module echo_games -j8
for pair in echo_core1_mp3:core1_mp3 echo_core1:core1 echo_core1_aac:core1_aac echo_core1_opus:core1_opus; do
    arm-none-eabi-objcopy -O binary "$DEVICE/${pair%%:*}.elf" "$DEVICE/${pair##*:}.bin"
done
arm-none-eabi-objcopy -O binary -j .module "$DEVICE/echo_scratch_module.elf" "$DEVICE/scratch_module.bin"
rm -rf "$DEVICE/games/bin"
mkdir -p "$DEVICE/games/bin"
for elf in "$DEVICE"/games/echo_game_*.elf; do
    id="$(basename "$elf" .elf)"
    arm-none-eabi-objcopy -O binary -j .module "$elf" "$DEVICE/games/bin/${id#echo_game_}.bin"
done
rm -rf "$OUT"
mkdir -p "$OUT/sd-card/.echo"
python3 "$ROOT/tools/build_neo_image.py" --version "$VERSION" --elf "$DEVICE/echo_device.elf" \
    --output "$OUT/DP3_V$VERSION.IMG" --overlay "$DEVICE/echo_rescan_overlay.elf" \
    --core1-mp3 "$DEVICE/core1_mp3.bin" --core1-flac "$DEVICE/core1.bin" \
    --core1-aac "$DEVICE/core1_aac.bin" --core1-opus "$DEVICE/core1_opus.bin" \
    --scratch "$DEVICE/scratch_module.bin" --games "$DEVICE/games/bin" --sd-output "$OUT/sd-card/.echo"
python3 "$ROOT/tools/lang_pack.py" --table "$ROOT/assets/lang/it.tsv" --elf "$DEVICE/echo_device.elf" \
    --output "$OUT/sd-card/.echo/lingua-it.bin"
GAME_ART="${GAME_ART:-$ROOT/assets/game}"
/usr/bin/python3 "$ROOT/tools/game_assets.py" --art "$GAME_ART/png" --levels "$GAME_ART/levels.json" \
    --output "$OUT/sd-card/.echo/games/groove/assets.bin"
for module in "$DEVICE"/games/bin/*.bin; do
    id="$(basename "$module" .bin)"
    mkdir -p "$OUT/sd-card/.echo/games/$id"
    printf "Files for the %s game: saves are written here.\n" "$id" > "$OUT/sd-card/.echo/games/$id/folder.txt"
done
for folder in "$ROOT"/src/games/*/sd; do
    [ -d "$folder" ] || continue
    id="$(basename "$(dirname "$folder")")"
    mkdir -p "$OUT/sd-card/.echo/games/$id"
    cp -R "$folder"/. "$OUT/sd-card/.echo/games/$id/"
done
mkdir -p "$OUT/sd-card/.echo/scratch"
cp "$ROOT"/assets/scratch/*.wav "$OUT/sd-card/.echo/scratch/"
cp "$ROOT/assets/scratch/scratch.txt" "$OUT/sd-card/.echo/scratch.txt"
rm -f "$OUT/RKNANOFW.IMG"
python3 -c "import sys; open(sys.argv[1], 'wb').write(bytes(240 * 320 * 2))" "$OUT/sd-card/.echo/boot.rgb565"
(cd "$OUT" && shasum -a 256 "DP3_V$VERSION.IMG" sd-card/.echo/*.bin sd-card/.echo/games/*.bin sd-card/.echo/boot.rgb565 | tr -d "\r" > SHA256SUMS.txt)
arm-none-eabi-size -A "$DEVICE/echo_device.elf" | grep -E "^\.(code|data|bss|noinit|high_ram) "
arm-none-eabi-size -A "$DEVICE/echo_scratch_module.elf" | grep -E "^\.(module|bss) "
for elf in "$DEVICE"/games/echo_game_*.elf; do
    echo "$(basename "$elf" .elf | sed 's/^echo_game_//'): $(arm-none-eabi-size -A "$elf" | awk '/^\.(module|bss) / {s += $2} END {print s}') of 73728 bytes"
done
