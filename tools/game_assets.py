import argparse
import json
import math
import struct
import sys
from pathlib import Path

W, H, HUD = 240, 320, 20
BAND = 8
PALETTE = 128
BG_BYTES = 23040
BG_OPS = (PALETTE + H) * 2
SPRITE_BYTES = 6400
SPRITES = 44
MAX_CONTROL = 96
LEVEL_RECORD = 28 + 2 * MAX_CONTROL * 4
COLOR_NAMES = ["red", "yellow", "green", "cyan", "violet", "pink", "orange", "silver"]
POWER_NAMES = ["slow", "reverse", "aim", "bomb"]
DISC_RGB = [(240, 40, 60), (255, 206, 30), (40, 205, 85), (30, 195, 245),
            (150, 85, 255), (255, 95, 200), (255, 140, 30), (200, 205, 215)]
DEFAULTS = dict(colours=4, chain=40, speed=20, rush_speed=100)


def rgb565(rgb):
    r, g, b = rgb[:3]
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def find(root, name):
    hits = sorted(Path(root).rglob(name))
    return hits[0] if hits else None


def load_levels(path):
    data = json.loads(Path(path).read_text())
    levels = []
    for raw in data["levels"] if isinstance(data, dict) else data:
        params = dict(DEFAULTS)
        params.update(raw.get("params", {}))
        for key in ("colors", "discs", "speed", "rush", "rush_speed"):
            if key in raw:
                params[{"colors": "colours", "discs": "chain", "rush": "rush_speed"}.get(key, key)] = raw[key]
        paths = []
        for p in raw["paths"]:
            points = p["points"] if isinstance(p, dict) else p
            paths.append([(int(round(x)), int(round(y))) for x, y in points])
        levels.append(dict(name=raw["name"], shooter=tuple(raw["shooter"]), paths=paths,
                           baked=bool(raw.get("baked", False)),
                           colors=int(params["colours"]), discs=int(params["chain"]),
                           speed=int(params["speed"]), rush=int(params["rush_speed"])))
    return levels


def spline(points, steps=32):
    out = []
    n = len(points)
    get = lambda i: points[max(0, min(n - 1, i))]
    for seg in range(n - 1):
        p0, p1, p2, p3 = get(seg - 1), get(seg), get(seg + 1), get(seg + 2)
        for k in range(steps + (1 if seg == n - 2 else 0)):
            t = k / steps
            out.append(tuple(0.5 * (2 * p1[a] + (-p0[a] + p2[a]) * t +
                                    (2 * p0[a] - 5 * p1[a] + 4 * p2[a] - p3[a]) * t * t +
                                    (-p0[a] + 3 * p1[a] - 3 * p2[a] + p3[a]) * t ** 3)
                             for a in (0, 1)))
    return out


def check_level(level, index):
    warnings = []
    sx, sy = level["shooter"]
    polys = [spline(p) for p in level["paths"]]
    total = 0
    for pi, poly in enumerate(polys):
        length = sum(math.dist(a, b) for a, b in zip(poly, poly[1:]))
        total += length
        if not 500 <= length <= 2200:
            warnings.append(f"path {pi} is {length:.0f} px long")
        near = min(math.dist((x, y), (sx, sy)) for x, y in poly)
        if near < 36:
            warnings.append(f"path {pi} passes {near:.1f} px from the shooter")
        if len(level["paths"][pi]) > MAX_CONTROL:
            warnings.append(f"path {pi} has {len(level['paths'][pi])} control points (max {MAX_CONTROL})")
    if total > 3300:
        warnings.append(f"paths total {total:.0f} px (game samples at most 3360)")
    for w in warnings:
        print(f"level {index + 1} {level['name']}: {w}", file=sys.stderr)
    return warnings


def level_record(level):
    name = level["name"].encode("ascii", "replace")[:15]
    out = bytearray(LEVEL_RECORD)
    out[0:len(name)] = name
    struct.pack_into("<hhBBBBB", out, 16, level["shooter"][0], level["shooter"][1],
                     max(2, min(8, level["colors"])), max(1, min(255, level["discs"])),
                     max(1, min(255, level["speed"])), max(1, min(255, level["rush"])),
                     len(level["paths"]))
    for p, points in enumerate(level["paths"][:2]):
        out[25 + p] = min(len(points), MAX_CONTROL)
        for i, (x, y) in enumerate(points[:MAX_CONTROL]):
            struct.pack_into("<hh", out, 28 + (p * MAX_CONTROL + i) * 4, x, y)
    return bytes(out)


def encode_row(cur, prev):
    out = bytearray()
    x = 0
    while x < W:
        up = 0
        while prev is not None and x + up < W and up < 64 and cur[x + up] == prev[x + up]:
            up += 1
        run = 1
        while x + run < W and run < 65 and cur[x + run] == cur[x]:
            run += 1
        if up >= 2 and up >= run:
            out.append(0xC0 | (up - 1))
            x += up
        elif run >= 2:
            out += bytes([0x80 | (run - 2), cur[x]])
            x += run
        elif up == 1:
            out.append(0xC0)
            x += 1
        else:
            out.append(cur[x])
            x += 1
    return bytes(out)


def encode_background(pixels):
    palette = []
    index = {}
    rows = []
    for y in range(H):
        row = []
        for x in range(W):
            c = pixels[y * W + x]
            if c not in index:
                if len(palette) >= PALETTE:
                    return None
                index[c] = len(palette)
                palette.append(c)
            row.append(index[c])
        rows.append(row)
    ops = bytearray()
    offsets = []
    for y, row in enumerate(rows):
        offsets.append(len(ops))
        ops += encode_row(row, rows[y - 1] if y % BAND else None)
    blob = struct.pack(f"<{PALETTE}H", *(palette + [0] * (PALETTE - len(palette))))
    blob += struct.pack(f"<{H}H", *offsets) + bytes(ops)
    return blob if len(blob) <= BG_BYTES else None


def sprite_image(art, *names):
    from PIL import Image
    for name in names:
        path = Path(art) / name
        if not path.exists():
            path = find(art, name)
        if path is not None and path.exists():
            image = Image.open(path).convert("RGBA")
            image.putalpha(image.getchannel("A").point(lambda a: 255 if a >= 128 else 0))
            return image
    return None


def paint_groove(canvas, level):
    from PIL import ImageDraw
    draw = ImageDraw.Draw(canvas)
    bands = [(10.0, (0x0B, 0x0B, 0x10)), (8.5, (0x2A, 0x26, 0x33)), (1.25, (0x3B, 0x35, 0x48))]
    polys = [spline(p, 64) for p in level["paths"]]
    for radius, color in bands:
        for poly in polys:
            for x, y in poly:
                draw.ellipse((x - radius + 0.5, y - radius + 0.5, x + radius - 0.5, y + radius - 0.5), fill=color)


def compose_background(image, level, art):
    canvas = image.convert("RGBA").resize((W, H))
    def stamp(sprite, cx, cy):
        if sprite is not None:
            canvas.alpha_composite(sprite, (int(cx - sprite.width // 2), int(cy - sprite.height // 2)))
    if level is not None:
        if not level.get("baked"):
            paint_groove(canvas, level)
        hole = sprite_image(art, "hole.png", "drain_0.png")
        entry = sprite_image(art, "entry_hole.png")
        for path in level["paths"]:
            x, y = path[0]
            if 0 <= x < W and HUD <= y < H:
                stamp(entry, x, y)
            stamp(hole, *path[-1])
        stamp(sprite_image(art, "platter.png", "deck_base.png"), *level["shooter"])
    stamp(sprite_image(art, "hud_bar.png"), W // 2, HUD // 2)
    return canvas.convert("RGB")


def pack_background(rgb_image):
    for colors in (None, 112, 96, 80, 64, 48, 40, 32, 24, 16):
        image = rgb_image if colors is None else rgb_image.quantize(colors=colors, dither=0).convert("RGB")
        pixels = [rgb565(p) for p in image.getdata()]
        blob = encode_background(pixels)
        if blob is not None:
            return blob, colors
    return None, None


def procedural_disc(c, frame):
    base = DISC_RGB[c]
    shade = lambda rgb, k: tuple(min(255, int(v * k)) for v in rgb)
    mix = lambda rgb, t: tuple(int(v + (255 - v) * t) for v in rgb)
    marks = [(2, 0), (0, 2), (-2, 0), (0, -2)]
    pixels = {}
    for y in range(15):
        for x in range(15):
            dx, dy = x - 7, y - 7
            r2 = dx * dx + dy * dy
            if r2 > 56:
                continue
            color = base
            if r2 > 42:
                color = shade(base, 0.43)
            elif 20 <= r2 <= 30:
                color = shade(base, 0.72)
            elif r2 <= 1:
                color = (18, 18, 28)
            elif r2 <= 9:
                color = mix(base, 0.7)
            elif dx + dy <= -7 and r2 > 30:
                color = mix(base, 0.4)
            if (dx, dy) == marks[frame]:
                color = shade(base, 0.58)
            pixels[(x, y)] = color
    return 15, 15, pixels


def procedural_round(rim, body, center):
    pixels = {}
    for y in range(9):
        for x in range(9):
            r2 = (x - 4) ** 2 + (y - 4) ** 2
            if r2 <= 20:
                pixels[(x, y)] = rim if r2 > 12 else center if r2 <= 1 else body
    return 9, 9, pixels


def image_sprite(path):
    from PIL import Image
    image = Image.open(path).convert("RGBA")
    pixels = {(x, y): image.getpixel((x, y))[:3] for y in range(image.height)
              for x in range(image.width) if image.getpixel((x, y))[3] >= 128}
    colors = {rgb565(c) for c in pixels.values()}
    if len(colors) > 15:
        quant = image.convert("RGB").quantize(colors=15, dither=0).convert("RGB")
        pixels = {k: quant.getpixel(k) for k in pixels}
    return image.width, image.height, pixels


def sprite_entry(w, h, pixels):
    palette = []
    for c in pixels.values():
        v = rgb565(c)
        if v not in palette:
            palette.append(v)
    palette = palette[:15]
    out = bytearray(2 + 32 + (w + 1) // 2 * h)
    out[0], out[1] = w, h
    for i, v in enumerate(palette):
        struct.pack_into("<H", out, 2 + (i + 1) * 2, v)
    stride = (w + 1) // 2
    for (x, y), c in pixels.items():
        v = rgb565(c)
        nib = palette.index(v) + 1 if v in palette else 1
        at = 34 + y * stride + x // 2
        out[at] |= nib if x & 1 else nib << 4
    if len(out) & 1:
        out.append(0)
    return bytes(out)


def first_path(art, *names):
    if not art:
        return None
    for name in names:
        path = Path(art) / name
        if path.exists():
            return path
    for name in names:
        path = find(art, name)
        if path is not None:
            return path
    return None


def build_sprites(art):
    entries = [None] * SPRITES
    sources = []
    for c, name in enumerate(COLOR_NAMES):
        for f in range(4):
            path = first_path(art, f"discs/disc_{name}_{f}.png", f"disc_{c}.png")
            entries[c * 4 + f] = image_sprite(path) if path else procedural_disc(c, f)
            sources.append(path is not None)
        path = first_path(art, f"discs/mini_{name}.png", f"mini_{name}.png")
        base = DISC_RGB[c]
        entries[32 + c] = image_sprite(path) if path else procedural_round(
            tuple(int(v * 0.43) for v in base), base, tuple(int(v + (255 - v) * 0.7) for v in base))
        sources.append(path is not None)
    for p, name in enumerate(POWER_NAMES):
        path = first_path(art, f"power_{name}.png", f"powerups/badge_{name}.png")
        entries[40 + p] = image_sprite(path) if path else procedural_round((18, 18, 28), (18, 18, 28), (18, 18, 28))
        sources.append(path is not None)
    blob = bytearray()
    offsets = []
    for w, h, pixels in entries:
        offsets.append(len(blob))
        blob += sprite_entry(w, h, pixels)
    if len(blob) > SPRITE_BYTES:
        raise SystemExit(f"sprites need {len(blob)} bytes, the game holds {SPRITE_BYTES}")
    head = struct.pack("<BB", SPRITES, 0) + struct.pack(f"<{SPRITES}H", *offsets)
    return head + bytes(blob), sum(sources)


def pack(art, levels_path, output):
    from PIL import Image
    levels = load_levels(levels_path) if levels_path else []
    for i, level in enumerate(levels):
        check_level(level, i)
    chunks = []
    sprites, from_art = build_sprites(art)
    chunks.append((b"SPRT", sprites))
    print(f"sprites: {len(sprites)} bytes, {from_art}/{SPRITES} from artwork")
    if levels:
        chunks.append((b"LEVL", struct.pack("<I", len(levels)) + b"".join(level_record(l) for l in levels)))
    for i, level in enumerate(levels[:12]):
        source = first_path(art, f"bg_{i:02d}.png")
        if source is None:
            continue
        blob, colors = pack_background(compose_background(Image.open(source), level, art))
        if blob is None:
            print(f"bg {source.name}: does not fit {BG_BYTES} bytes, the game draws its own", file=sys.stderr)
            continue
        print(f"bg {source.name}: {len(blob)} bytes" + (f" (reduced to {colors} colours)" if colors else ""))
        chunks.append((f"BG{i:02d}".encode(), blob))
    title = first_path(art, "title.png", "backgrounds/title.png")
    if title is not None:
        blob, colors = pack_background(compose_background(Image.open(title), None, art))
        if blob is not None:
            print(f"title: {len(blob)} bytes" + (f" (reduced to {colors} colours)" if colors else ""))
            chunks.append((b"BGTI", blob))
    header = bytearray(b"GCA1" + struct.pack("<I", len(chunks)))
    offset = 8 + 12 * len(chunks)
    body = bytearray()
    for tag, data in chunks:
        header += tag + struct.pack("<II", offset + len(body), len(data))
        body += data
        body += bytes((-len(body)) % 4)
    Path(output).parent.mkdir(parents=True, exist_ok=True)
    Path(output).write_bytes(bytes(header + body))
    print(f"wrote {output}: {len(header) + len(body)} bytes, {len(levels)} levels")


def emit_c(levels, output):
    lines = ["#include \"game/gc.h\"", "", "typedef struct Builtin {", "    char name[GC_NAME];",
             "    uint8_t shooter[2];", "    uint8_t colors;", "    uint8_t discs;", "    uint8_t speed;",
             "    uint8_t rush;", "    uint8_t counts[GC_MAX_PATHS];", "    uint16_t start;", "} Builtin;", ""]
    points = []
    records = []
    for level in levels[:12]:
        start = len(points)
        counts = []
        for path in level["paths"][:2]:
            counts.append(min(len(path), MAX_CONTROL))
            encoded = [((x + 16) // 2, (y + 16) // 2) for x, y in path[:MAX_CONTROL]]
            if any(not 0 <= v <= 255 for pair in encoded for v in pair):
                raise SystemExit(f"{level['name']}: a control point is outside -16..494")
            points += encoded
        counts += [0] * (2 - len(counts))
        sx, sy = level["shooter"]
        records.append(f"    {{\"{level['name'][:15]}\", {{{(sx + 16) // 2}, {(sy + 16) // 2}}}, "
                       f"{level['colors']}, {level['discs']}, {level['speed']}, {level['rush']}, "
                       f"{{{counts[0]}, {counts[1]}}}, {start}}},")
    lines.append(f"static const uint8_t POINTS[{len(points)}][2] = {{")
    row = []
    for x, y in points:
        row.append(f"{{{x}, {y}}}")
        if len(row) == 8:
            lines.append("    " + ", ".join(row) + ",")
            row = []
    if row:
        lines.append("    " + ", ".join(row) + ",")
    lines += ["};", "", f"static const Builtin LEVELS[GC_BUILTIN_LEVELS] = {{"] + records + ["};", ""]
    lines += ["bool gc_builtin_level(uint8_t index, GcLevel *level)", "{",
              "    const Builtin *b = &LEVELS[index % GC_BUILTIN_LEVELS];",
              "    *level = (GcLevel){.colors = b->colors, .discs = b->discs, .speed = b->speed, .rush = b->rush};",
              "    for (int i = 0; i < GC_NAME; i++) {", "        level->name[i] = b->name[i];", "    }",
              "    level->shooter_x = (int16_t)(b->shooter[0] * 2 - 16);",
              "    level->shooter_y = (int16_t)(b->shooter[1] * 2 - 16);",
              "    int at = b->start;", "    for (int p = 0; p < GC_MAX_PATHS && b->counts[p] > 0; p++) {",
              "        level->paths++;", "        level->counts[p] = b->counts[p];",
              "        for (int i = 0; i < b->counts[p]; i++, at++) {",
              "            level->points[p][i][0] = (int16_t)(POINTS[at][0] * 2 - 16);",
              "            level->points[p][i][1] = (int16_t)(POINTS[at][1] * 2 - 16);", "        }", "    }",
              "    return true;", "}", ""]
    Path(output).write_text("\n".join(lines))
    print(f"wrote {output}: {len(points)} control points")


def main():
    parser = argparse.ArgumentParser(description="Pack Groove Chain artwork into /.echo/game/assets.bin")
    parser.add_argument("--art", type=Path, help="artwork folder (PNG files, searched recursively)")
    parser.add_argument("--levels", type=Path, help="levels.json")
    parser.add_argument("--output", type=Path, help="assets.bin to write")
    parser.add_argument("--emit-c", type=Path, help="write the built-in level table (C source)")
    args = parser.parse_args()
    levels = load_levels(args.levels) if args.levels else []
    if args.emit_c:
        if len(levels) < 12:
            raise SystemExit("the built-in table needs 12 levels")
        emit_c(levels, args.emit_c)
    if args.output:
        pack(args.art, args.levels, args.output)


if __name__ == "__main__":
    main()
