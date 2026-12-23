import argparse
import re
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.exit("png_sprite.py needs Pillow: run it with /usr/bin/python3 on macOS")


def rgb565(red, green, blue):
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)


def sprite_source(path, name, threshold):
    image = Image.open(path).convert("RGBA")
    width, height = image.size
    if width > 240 or height > 320:
        raise ValueError(f"{path} is larger than the screen")
    pixels = []
    mask = []
    opaque = True
    for y in range(height):
        row_bits = [0] * ((width + 7) // 8)
        for x in range(width):
            red, green, blue, alpha = image.getpixel((x, y))
            visible = alpha >= threshold
            opaque &= visible
            pixels.append(rgb565(red, green, blue) if visible else 0)
            if visible:
                row_bits[x // 8] |= 0x80 >> (x % 8)
        mask.extend(row_bits)
    lines = [f"static const GsColor {name}_PIXELS[{width * height}] = {{"]
    for start in range(0, len(pixels), 12):
        lines.append("    " + ", ".join(f"0x{value:04X}" for value in pixels[start:start + 12]) + ",")
    lines.append("};")
    mask_name = "NULL"
    if not opaque:
        mask_name = f"{name}_MASK"
        lines.append(f"static const uint8_t {name}_MASK[{len(mask)}] = {{")
        for start in range(0, len(mask), 16):
            lines.append("    " + ", ".join(f"0x{value:02X}" for value in mask[start:start + 16]) + ",")
        lines.append("};")
    lines.append(f"static const GsSprite {name} = {{{width}, {height}, {name}_PIXELS, {mask_name}}};")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description="Turn PNG files into GsSprite C arrays (RGB565 + 1-bit mask)")
    parser.add_argument("pngs", nargs="+", type=Path)
    parser.add_argument("--output", type=Path, required=True, help="C header to write, e.g. src/games/<id>/sprites.h")
    parser.add_argument("--alpha", type=int, default=128, help="alpha at or above which a pixel is drawn")
    args = parser.parse_args()
    parts = ["#pragma once\n", "#include <stddef.h>\n", '#include "gs.h"\n']
    for png in args.pngs:
        name = re.sub(r"[^A-Za-z0-9]", "_", png.stem).upper()
        if name[0].isdigit():
            name = "S_" + name
        parts.append(sprite_source(png, name, args.alpha))
    args.output.write_text("\n".join(parts))
    print(f"wrote {args.output}: {len(args.pngs)} sprites")


if __name__ == "__main__":
    main()
