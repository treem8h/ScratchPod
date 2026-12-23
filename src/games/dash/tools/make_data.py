import argparse
import json
import math
from pathlib import Path

PIT = 0xFFFF
KEY = 0xF81F

OBJ_NOTE = 1
OBJ_SPRING = 2
OBJ_SPIKES = 3
OBJ_PLATFORM = 4
OBJ_CHECKPOINT = 5
OBJ_GOAL = 6
OBJ_LOOP = 7
OBJ_BUG = 8
OBJ_DRONE = 9
OBJ_BOSS = 10

STYLE_WAVE = 0
STYLE_EQ = 1

ART_SPRITES = [
    ("NOTE0", "items/note_0"), ("NOTE1", "items/note_1"), ("NOTE2", "items/note_2"), ("NOTE3", "items/note_3"),
    ("SPARK0", "items/sparkle_0"), ("SPARK1", "items/sparkle_1"), ("SPARK2", "items/sparkle_2"),
    ("SPRING0", "objects/spring_0"), ("SPRING1", "objects/spring_1"),
    ("SPIKES", "objects/spikes"),
    ("MIC0", "objects/checkpoint_0"), ("MIC1", "objects/checkpoint_1"),
    ("PLAT_L", "tiles/platform_l"), ("PLAT_M", "tiles/platform_m"), ("PLAT_R", "tiles/platform_r"),
    ("DRONE0", "enemies/buzzer_0"), ("DRONE1", "enemies/buzzer_1"),
    ("POOF0", "enemies/poof_0"), ("POOF1", "enemies/poof_1"), ("POOF2", "enemies/poof_2"),
]

BUG_FRAMES = [
    [
        "................",
        "..c.......m.....",
        "...c.....m......",
        "....k...k.......",
        "...kkkkkkkkk....",
        "..kKKKKKKKKKk...",
        ".kKwrKKKKmmKKk..",
        ".kKwwKKKKKKKKkc.",
        "ckKKKKcccKKKKk..",
        ".kKKKKKKKKKmmKk.",
        ".kKKmmKKKKKKKk..",
        "..kKKKKKKKKKk...",
        "...kkkkkkkkk....",
        "..l..l...l..l...",
        ".l..l...l..l....",
        "................",
    ],
    [
        "................",
        "...c.....m......",
        "...c.....m......",
        "....k...k.......",
        "...kkkkkkkkk....",
        "..kKKKKKKmmKk...",
        ".kKwrKKKKKKKKk..",
        "mkKwwKKKKKKKKk..",
        ".kKKKKKKKcccKkc.",
        ".kKmmKKKKKKKKk..",
        ".kKKKKKKKKmmKk..",
        "..kKKKKKKKKKk...",
        "...kkkkkkkkk....",
        "...l..l...l..l..",
        "....l..l...l..l.",
        "................",
    ],
]

BUG_COLORS = {
    "k": (10, 8, 16), "K": (70, 44, 96), "w": (255, 255, 255), "r": (255, 40, 60),
    "c": (40, 240, 255), "m": (255, 60, 200), "l": (150, 150, 170),
}


def rgb565(red, green, blue):
    value = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)
    return 0xF81E if value == KEY else value


def art_sprite(root, path):
    meta = json.loads((root / f"{path}.json").read_text())
    width, height = meta["w"], meta["h"]
    raw = (root / f"{path}.rgb565").read_bytes()
    pixels = [raw[i] | (raw[i + 1] << 8) for i in range(0, len(raw), 2)]
    mask_path = root / f"{path}.mask"
    if meta.get("mask") and mask_path.exists():
        mask = mask_path.read_bytes()
        stride = (width + 7) // 8
        for y in range(height):
            for x in range(width):
                if not mask[y * stride + x // 8] & (0x80 >> (x % 8)):
                    pixels[y * width + x] = KEY
                elif pixels[y * width + x] == KEY:
                    pixels[y * width + x] = 0xF81E
    return width, height, pixels


def ascii_sprite(rows, colors):
    pixels = []
    for row in rows:
        for char in row:
            pixels.append(KEY if char == "." else rgb565(*colors[char]))
    return len(rows[0]), len(rows), pixels


class Level:
    def __init__(self, name, height):
        self.name = name
        self.h = height
        self.cols = []
        self.objs = []
        self.start = None

    def at(self):
        return len(self.cols)

    def add(self, h1, style=STYLE_WAVE):
        self.cols.append((self.h, h1, style))
        self.h = h1

    def flat(self, count, style=STYLE_WAVE):
        for _ in range(count):
            self.add(self.h, style)

    def ramp(self, count, dh, style=STYLE_WAVE):
        for _ in range(count):
            self.add(self.h + dh, style)

    def jump_to(self, height):
        self.h = height

    def pit(self, count):
        for _ in range(count):
            self.cols.append((PIT, PIT, STYLE_WAVE))

    def wave(self, count, amp, period, kind="sine"):
        base = self.h
        for i in range(count):
            t = (i + 1) / period
            if kind == "sine":
                f = math.sin(2 * math.pi * t)
            else:
                phase = t % 1.0
                f = 4 * phase if phase < 0.25 else 2 - 4 * phase if phase < 0.75 else 4 * phase - 4
            target = int(round((base - amp * f) / 2)) * 2
            dh = max(-16, min(16, target - self.h))
            self.add(self.h + dh)

    def stairs(self, steps, width, dh):
        for _ in range(steps):
            self.h += dh
            self.flat(width, STYLE_EQ)

    def ground(self, x):
        col = self.cols[x // 16]
        if col[0] == PIT:
            return None
        return col[0] + (col[1] - col[0]) * (x % 16) // 16

    def obj(self, kind, x, y, param=0):
        self.objs.append((kind, param, int(x), int(y)))

    def notes(self, col, count, lift=28, gap=20):
        for i in range(count):
            x = col * 16 + 8 + i * gap
            g = self.ground(x)
            if g is not None:
                self.obj(OBJ_NOTE, x, g - lift)

    def note_arc(self, col, count, height, width):
        g = self.ground(col * 16 + 8)
        for i in range(count):
            t = i / (count - 1)
            x = col * 16 + 8 + t * width
            y = g - 24 - height * math.sin(math.pi * t)
            self.obj(OBJ_NOTE, x, y)

    def on_ground(self, kind, col, param=0, offset=8):
        x = col * 16 + offset
        self.obj(kind, x, self.ground(x), param)

    def platform(self, col, tiles, lift):
        g = self.ground(col * 16)
        y = (g if g is not None else self.h) - lift
        self.obj(OBJ_PLATFORM, col * 16, y, tiles)
        return y

    def loop(self, col):
        x = col * 16
        self.obj(OBJ_LOOP, x, self.ground(x))

    def drone(self, col, lift, reach=3):
        x = col * 16 + 8
        self.obj(OBJ_DRONE, x, self.ground(x) - lift, reach)


def level_sine():
    v = Level("SINE FIELDS", 400)
    v.flat(16)
    v.start = (64, 400)
    v.notes(9, 5)
    v.wave(32, 40, 16)
    v.note_arc(18, 5, 30, 96)
    v.on_ground(OBJ_BUG, 26, 3)
    v.note_arc(34, 5, 30, 96)
    v.flat(6)
    v.ramp(6, 12)
    c = v.at()
    v.flat(14)
    v.loop(c + 7)
    v.notes(c + 1, 4, 24, 16)
    v.on_ground(OBJ_CHECKPOINT, c + 12)
    c = v.at()
    v.flat(8)
    v.on_ground(OBJ_SPRING, c + 3)
    py = v.platform(c + 6, 4, 120)
    for i in range(4):
        v.obj(OBJ_NOTE, (c + 6) * 16 + 8 + i * 16, py - 14)
    v.flat(4)
    c = v.at()
    v.pit(4)
    v.note_arc(c - 1, 5, 36, 96)
    v.flat(8)
    c = v.at()
    v.wave(40, 52, 20)
    v.drone(c + 5, 72)
    v.drone(c + 25, 72)
    v.note_arc(c + 2, 6, 40, 120)
    v.on_ground(OBJ_BUG, c + 14, 2)
    v.on_ground(OBJ_BUG, c + 34, 2)
    v.flat(8)
    v.ramp(8, -8)
    v.flat(4)
    c = v.at()
    v.on_ground(OBJ_SPIKES, c - 2)
    v.pit(3)
    v.flat(10)
    v.notes(c + 4, 5)
    c = v.at()
    v.wave(24, 32, 12, "tri")
    v.note_arc(c + 1, 5, 24, 80)
    v.on_ground(OBJ_BUG, c + 18, 2)
    c = v.at()
    v.flat(18)
    v.on_ground(OBJ_GOAL, c + 10)
    return v


def level_stairs():
    v = Level("EQ STAIRS", 400)
    v.flat(14)
    v.start = (64, 400)
    v.notes(8, 4)
    c = v.at()
    v.stairs(6, 2, -8)
    v.flat(4, STYLE_EQ)
    v.notes(c + 12, 3, 30)
    v.stairs(6, 2, 8)
    v.flat(6)
    v.drone(v.at() - 3, 64)
    c = v.at()
    v.pit(3)
    v.note_arc(c - 1, 4, 30, 64)
    v.flat(6)
    c = v.at()
    for i in range(6):
        v.jump_to(v.h + (-8 if i % 2 == 0 else 8))
        v.flat(2, STYLE_EQ)
    v.notes(c, 6, 36, 32)
    v.flat(4)
    v.on_ground(OBJ_SPRING, v.at() - 2)
    c = v.at()
    v.jump_to(v.h - 96)
    v.stairs(1, 6, 0)
    v.notes(c + 1, 4, 24, 16)
    v.on_ground(OBJ_BUG, c + 3, 2)
    v.jump_to(v.h + 96)
    v.flat(4)
    v.on_ground(OBJ_CHECKPOINT, v.at() - 2)
    c = v.at()
    v.pit(8)
    v.platform(c + 1, 3, 8)
    v.platform(c + 5, 2, 24)
    v.notes(c + 1, 3, 34, 16)
    v.flat(6)
    c = v.at()
    v.stairs(4, 2, -8)
    v.stairs(1, 3, -24)
    v.stairs(5, 2, 8)
    v.flat(2)
    v.stairs(5, 2, 8)
    v.drone(c + 15, 96, 3)
    v.flat(8)
    v.notes(v.at() - 7, 5)
    c = v.at()
    for i in range(10):
        v.jump_to(400 + 60 - [0, 8, 16, 24, 16, 8, 16, 24, 32, 16][i])
        v.flat(2, STYLE_EQ)
    v.drone(c + 6, 84, 4)
    v.drone(c + 14, 84, 4)
    v.jump_to(460)
    v.flat(8)
    v.on_ground(OBJ_BUG, v.at() - 4, 2)
    c = v.at()
    v.pit(4)
    v.flat(6)
    v.on_ground(OBJ_SPIKES, v.at() - 3)
    v.flat(4)
    c = v.at()
    v.flat(18)
    v.on_ground(OBJ_GOAL, c + 10)
    return v


def level_saw():
    v = Level("SAW CLIFFS", 520)
    v.flat(12)
    v.start = (64, 520)
    v.notes(6, 4)
    for i in range(3):
        c = v.at()
        v.ramp(8, -12)
        v.flat(2)
        v.notes(c + 8, 2, 24, 16)
        v.jump_to(v.h + 64)
        v.flat(4)
        if i == 1:
            v.on_ground(OBJ_BUG, c + 11, 1)
    v.flat(2)
    v.ramp(6, 14)
    c = v.at()
    v.flat(14)
    v.loop(c + 6)
    v.on_ground(OBJ_CHECKPOINT, c + 12)
    v.flat(4)
    c = v.at()
    v.pit(3)
    v.flat(4)
    v.on_ground(OBJ_SPIKES, v.at() - 2)
    v.flat(4)
    c = v.at()
    v.wave(24, 48, 12, "tri")
    v.drone(c + 3, 64)
    v.drone(c + 15, 64)
    v.on_ground(OBJ_BUG, c + 10, 2)
    v.note_arc(c, 5, 30, 90)
    for i in range(2):
        c = v.at()
        v.ramp(6, -16)
        v.flat(2)
        v.jump_to(v.h + 80)
        v.flat(5)
        v.notes(c + 8, 3, 26, 16)
    v.on_ground(OBJ_SPRING, v.at() - 2)
    c = v.at()
    v.flat(3)
    py = v.platform(c + 2, 5, 130)
    for i in range(5):
        v.obj(OBJ_NOTE, (c + 2) * 16 + 8 + i * 16, py - 14)
    v.flat(10)
    v.pit(4)
    v.flat(6)
    v.on_ground(OBJ_CHECKPOINT, v.at() - 3)
    v.ramp(6, 14)
    c = v.at()
    v.flat(14)
    v.loop(c + 6)
    v.flat(4)
    c = v.at()
    v.wave(32, 36, 16)
    v.on_ground(OBJ_BUG, c + 6, 2)
    v.on_ground(OBJ_BUG, c + 22, 2)
    v.drone(c + 14, 80, 4)
    v.note_arc(c + 2, 6, 40, 110)
    c = v.at()
    v.flat(18)
    v.on_ground(OBJ_GOAL, c + 10)
    return v


def level_boss():
    v = Level("FEEDBACK CORE", 400)
    v.jump_to(240)
    v.flat(1, STYLE_EQ)
    v.jump_to(400)
    v.flat(13)
    v.jump_to(240)
    v.flat(1, STYLE_EQ)
    v.start = (48, 400)
    v.obj(OBJ_BOSS, 120, 300)
    return v


def c_array(name, ctype, values, per_line=12, fmt="{}"):
    lines = [f"static const {ctype} {name}[{len(values)}] = {{"]
    for start in range(0, len(values), per_line):
        lines.append("    " + ", ".join(fmt.format(v) for v in values[start:start + per_line]) + ",")
    lines.append("};")
    return lines


def emit(levels, sprites, output):
    out = ['#include "dash_internal.h"', ""]
    for name, (w, h, pixels) in sprites.items():
        out += c_array(f"PX_{name}", "GsColor", pixels, 12, "0x{:04X}")
    out.append("")
    out.append("const DashSprite DASH_SPRITES[DASH_SPRITE_COUNT] = {")
    for name, (w, h, _) in sprites.items():
        out.append(f"    [SPR_{name}] = {{{w}, {h}, PX_{name}}},")
    out.append("};")
    out.append("")
    for index, level in enumerate(levels):
        heights = []
        styles = []
        for h0, h1, style in level.cols:
            heights += [h0, h1]
            styles.append(style)
        out += c_array(f"HEIGHTS_{index}", "uint16_t", heights, 16)
        out += c_array(f"STYLES_{index}", "uint8_t", styles, 32)
        objs = sorted(level.objs, key=lambda o: (o[2], o[3]))
        out.append(f"static const DashObjectDef OBJECTS_{index}[{len(objs)}] = {{")
        for kind, param, x, y in objs:
            out.append(f"    {{{kind}, {param}, {x}, {y}}},")
        out.append("};")
    out.append("")
    out.append("const DashLevel DASH_LEVELS[DASH_LEVEL_COUNT] = {")
    for index, level in enumerate(levels):
        objs = len(level.objs)
        sx, sy = level.start
        out.append(f'    {{"{level.name}", {len(level.cols)}, {objs}, {sx}, {sy}, HEIGHTS_{index}, STYLES_{index}, OBJECTS_{index}}},')
    out.append("};")
    out.append("")
    output.write_text("\n".join(out))
    header = ["#pragma once", "", "enum {"]
    for i, name in enumerate(sprites):
        header.append(f"    SPR_{name} = {i},")
    header.append(f"    DASH_SPRITE_COUNT = {len(sprites)}")
    header.append("};")
    header.append("")
    output.with_name("dash_sprites.h").write_text("\n".join(header))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--art", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    root = Path(args.art)
    sprites = {}
    for name, path in ART_SPRITES:
        sprites[name] = art_sprite(root, path)
    for i, rows in enumerate(BUG_FRAMES):
        sprites[f"BUG{i}"] = ascii_sprite(rows, BUG_COLORS)
    levels = [level_sine(), level_stairs(), level_saw(), level_boss()]
    for level in levels:
        print(level.name, len(level.cols), "columns", len(level.objs), "objects")
    emit(levels, sprites, Path(args.output))


main()
