import argparse
import struct
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.exit("make_art.py needs Pillow: run it with /usr/bin/python3 on macOS")

COLOURS = ["red", "yellow", "green", "cyan", "violet", "orange"]
SPRITES = (
    [("SPEAKER_" + c.upper(), f"bricks/speaker_{c}") for c in COLOURS]
    + [("TAPE_" + c.upper(), f"bricks/tape_{c}") for c in COLOURS]
    + [("CRATE_" + c.upper(), f"bricks/crate_{c}") for c in COLOURS]
    + [
        ("HARD_0", "bricks/hard_0"),
        ("HARD_1", "bricks/hard_1"),
        ("HARD_2", "bricks/hard_2"),
        ("METAL", "bricks/metal"),
        ("CRACK_0", "fx/crack_0"),
        ("CRACK_1", "fx/crack_1"),
        ("PAD_NORMAL_0", "paddle/paddle_normal_0"),
        ("PAD_NORMAL_1", "paddle/paddle_normal_1"),
        ("PAD_WIDE_0", "paddle/paddle_wide_0"),
        ("PAD_WIDE_1", "paddle/paddle_wide_1"),
        ("PAD_LASER", "paddle/paddle_laser"),
        ("SHOT", "ball/laser_shot"),
    ]
    + [
        (f"CAP_{name.upper()}_{frame}", f"powerups/cap_{name}_{frame}")
        for name in ["wide", "multi", "slow", "laser", "catch", "life"]
        for frame in (0, 1)
    ]
    + [
        ("ICON_LIFE", "ui/icon_life"),
        ("WORD_STAGE_CLEAR", "ui/word_stage_clear"),
        ("WORD_BALL_LOST", "ui/word_ball_lost"),
        ("WORD_MULTIBALL", "ui/word_multiball"),
    ]
)
BACKGROUNDS = ["bg_0_foam", "bg_1_mixer", "bg_2_city", "bg_3_stage"]
BG_LIMIT = 10240


def rgb565(colour):
    red, green, blue = colour[:3]
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)


def distance(a, b):
    return sum((x - y) * (x - y) for x, y in zip(a[:3], b[:3]))


def reduce_colours(counts, limit):
    colours = dict(counts)
    mapping = {colour: colour for colour in colours}
    while len(colours) > limit:
        keys = sorted(colours)
        best = None
        for i, a in enumerate(keys):
            for b in keys[i + 1:]:
                score = distance(a, b) * min(colours[a], colours[b])
                if best is None or score < best[0]:
                    best = (score, a, b)
        _, a, b = best
        keep, drop = (a, b) if colours[a] >= colours[b] else (b, a)
        colours[keep] += colours.pop(drop)
        for source, target in mapping.items():
            if target == drop:
                mapping[source] = keep
    return mapping


def sprite(path):
    image = Image.open(path).convert("RGBA")
    width, height = image.size
    pixels = list(image.getdata())
    counts = {}
    for pixel in pixels:
        if pixel[3] >= 128:
            counts[pixel[:3]] = counts.get(pixel[:3], 0) + 1
    mapping = reduce_colours(counts, 15)
    palette = sorted(set(mapping.values()))
    index = {colour: i + 1 for i, colour in enumerate(palette)}
    nibbles = [index[mapping[p[:3]]] if p[3] >= 128 else 0 for p in pixels]
    if len(nibbles) % 2:
        nibbles.append(0)
    data = bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))
    words = tuple([0] + [rgb565(c) for c in palette] + [0] * (15 - len(palette)))
    return width, height, words, data


def background(path):
    image = Image.open(path).convert("RGB")
    width, height = image.size
    assert (width, height) == (240, 320), path
    pixels = image.load()
    rows = [tuple(pixels[x, y] for x in range(width)) for y in range(height)]
    counts = {}
    for row in rows:
        for colour in row:
            counts[colour] = counts.get(colour, 0) + 1
    mapping = reduce_colours(counts, 255)
    palette = sorted(set(mapping.values()))
    index = {colour: i for i, colour in enumerate(palette)}
    runs = bytearray()
    seen = {}
    offsets = []
    for row in rows:
        if row in seen:
            offsets.append(seen[row])
            continue
        seen[row] = len(runs)
        offsets.append(len(runs))
        x = 0
        while x < width:
            colour = index[mapping[row[x]]]
            length = 1
            while x + length < width and length < 256 and index[mapping[row[x + length]]] == colour:
                length += 1
            runs += bytes((length - 1, colour))
            x += length
    blob = struct.pack("<BB", len(palette), 0)
    blob += struct.pack(f"<{len(palette)}H", *[rgb565(c) for c in palette])
    blob += struct.pack("<320H", *offsets)
    blob += runs
    if len(blob) % 4:
        blob += bytes(4 - len(blob) % 4)
    return blob


def c_bytes(data, indent="    "):
    lines = []
    for start in range(0, len(data), 16):
        lines.append(indent + ", ".join(f"0x{b:02X}" for b in data[start:start + 16]) + ",")
    return lines


def main():
    parser = argparse.ArgumentParser(description="Convert the Crate Breaker art pack")
    parser.add_argument("art", type=Path, help="art pack folder holding png/")
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--backgrounds", type=Path, required=True)
    args = parser.parse_args()
    png = args.art / "png"
    palettes = []
    data = bytearray()
    entries = []
    for name, file in SPRITES:
        width, height, words, packed = sprite(png / f"{file}.png")
        if words not in palettes:
            palettes.append(words)
        entries.append((name, width, height, palettes.index(words), len(data)))
        data += packed
    hud = Image.open(png / "ui/hud_bar.png").convert("RGB")
    hud_rows = [rgb565(hud.getpixel((0, y))) for y in range(hud.size[1])]
    lines = ["#pragma once", "", "#include <stdint.h>", "", '#include "gs.h"', "", "enum {"]
    for i, (name, *_rest) in enumerate(entries):
        lines.append(f"    ART_{name} = {i},")
    lines += [f"    ART_COUNT = {len(entries)},", f"    HUD_ROWS = {len(hud_rows)}", "};", ""]
    lines.append("typedef struct Art {")
    lines += ["    uint8_t w;", "    uint8_t h;", "    uint8_t palette;", "    uint8_t spare;", "    uint16_t offset;", "} Art;", ""]
    lines.append(f"static const GsColor ART_PALETTES[{len(palettes)}][16] = {{")
    for words in palettes:
        lines.append("    {" + ", ".join(f"0x{w:04X}" for w in words) + "},")
    lines += ["};", "", f"static const uint8_t ART_DATA[{len(data)}] = {{"]
    lines += c_bytes(data)
    lines += ["};", "", "static const Art ART[ART_COUNT] = {"]
    for name, width, height, palette, offset in entries:
        lines.append(f"    {{{width}, {height}, {palette}, 0, {offset}}},")
    lines += ["};", "", "static const GsColor HUD_COLOURS[HUD_ROWS] = {"]
    lines.append("    " + ", ".join(f"0x{w:04X}" for w in hud_rows) + ",")
    lines += ["};", ""]
    args.header.write_text("\n".join(lines))
    blobs = [background(png / "backgrounds" / f"{name}.png") for name in BACKGROUNDS]
    header_size = 8 + 8 * len(blobs)
    table = bytearray(b"BKBG" + struct.pack("<I", len(blobs)))
    offset = header_size
    for blob in blobs:
        if len(blob) > BG_LIMIT:
            sys.exit(f"background {len(blob)} bytes is over {BG_LIMIT}")
        table += struct.pack("<II", offset, len(blob))
        offset += len(blob)
    args.backgrounds.parent.mkdir(parents=True, exist_ok=True)
    args.backgrounds.write_bytes(bytes(table) + b"".join(blobs))
    print(f"{len(entries)} sprites, {len(palettes)} palettes, {len(data)} data bytes")
    print("backgrounds: " + ", ".join(str(len(b)) for b in blobs) + f" bytes (limit {BG_LIMIT})")


if __name__ == "__main__":
    main()
