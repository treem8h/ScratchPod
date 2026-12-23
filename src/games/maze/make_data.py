"""Note Runner data: packs the art in art/ into 4-bit sprites and the eight
mazes below into maze_data.h.

    /usr/bin/python3 src/games/maze/make_data.py [--png maze-previews-folder]

Mazes are written as half rows (columns 0-14, column 14 is the centre) and
mirrored. Each row lists its open columns ("1-6,8,10-14"); everything else is
wall. The enemy pen (door row R, 7 x 4 tiles) and the corridor ring around it
are added to every maze. The script refuses a maze with a dead end, a 2 x 2
open area, an unreachable corridor or a broken border.
"""
import argparse
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.exit("make_data.py needs Pillow: run it with /usr/bin/python3 on macOS")

HERE = Path(__file__).resolve().parent
COLS, ROWS, HALF = 29, 37, 15
TILESETS = ["circuit", "neon", "cable"]

# Tile codes (must match maze.c).
FLOOR, NOTE, MUTE, WALL, DOOR, PEN, TUNNEL = 0, 1, 2, 3, 4, 5, 6

# ---------------------------------------------------------------- mazes
# keys: name, set, rows {row: spec}, mute [(col,row)] (half), hero row,
# bonus row, pen door row, bare: [(c0,r0,c1,r1)] half rects without notes.
MAZES = [
    dict(name="Motherboard", set="circuit", pen=16, hero=26, bonus=20,
         mute=[(1, 3), (1, 30)],
         rows={
             1: "1-14", 2: "1,5,10", 3: "1,5,10",
             4: "1-5,8-14", 5: "3,8,12", 6: "3,8,12",
             7: "1-3,6-12", 8: "1,6,10", 9: "1,6,10",
             10: "1-6,10-14", 11: "4,10", 12: "4,10",
             13: "0-4,7-10", 14: "4,7", 15: "4-10",
             16: "4", 17: "4", 18: "4", 19: "4", 20: "4-10",
             21: "4,7", 22: "4,7", 23: "1-4,7-13", 24: "1,10,13",
             25: "1,10,13", 26: "1-7,10-14", 27: "1,4,7", 28: "1,4,7",
             29: "1-4,7-13", 30: "1,4,13", 31: "1,4,13",
             32: "1-10,13-14", 33: "1,7,10,13", 34: "1,7,10,13", 35: "1-7,10-13",
         }),
]


def rows_of(*parts):
    """("r0-r1", "spec") pairs -> {row: spec}; a row listed twice merges."""
    rows = {}
    for span, spec in parts:
        a, _, b = span.partition("-")
        for row in range(int(a), int(b or a) + 1):
            rows[row] = (rows[row] + "," + spec) if row in rows else spec
    return rows


MAZES += [
    dict(name="Neon Alley", set="neon", pen=14, hero=27, bonus=18, mute=[(1, 7), (1, 33)],
         rows=rows_of(("1", "1-6,9-14"), ("2-3", "1,6,9"), ("4", "1-14"), ("5-6", "3,6,12"),
                      ("7", "1-3,6-9,12-14"), ("8-9", "1,9"), ("10", "0-5,9-10"), ("11-12", "5,10"),
                      ("13", "5-9"), ("14-15", "5"), ("16", "0-5"), ("17", "5"), ("18", "3-9"),
                      ("19-20", "3,7"), ("21", "1-3,7-12"), ("22-23", "1,12"), ("24", "1-9,12-14"),
                      ("25-26", "4,9"), ("27", "1-4,9-14"), ("28-29", "1,11"), ("30", "1-11"),
                      ("31-32", "3,8"), ("33", "1-3,8-14"), ("34", "1,14"), ("35", "1-14"))),
    dict(name="Patch Bay", set="cable", pen=16, hero=26, bonus=20, mute=[(1, 3), (1, 31)],
         rows=rows_of(("1", "1-13"), ("2-3", "1,7,13"), ("4", "1-14"), ("5-6", "1,4,10,13"),
                      ("7", "1-4,7-13"), ("8-9", "1,7,13"), ("10", "1-14"), ("11-12", "4,10"),
                      ("13", "4-10"), ("14", "4,10"), ("15-17", "4"), ("18", "0-4"), ("19", "4"),
                      ("20", "4-9"), ("21-22", "4,7"), ("23", "1-13"), ("24-25", "1,7,13"),
                      ("26", "1-4,7-14"), ("27-28", "1,4,10"), ("29", "1-13"), ("30-31", "1,7,13"),
                      ("32", "1-4,7-14"), ("33-34", "1,4,10,13"), ("35", "1-13"))),
    dict(name="Equalizer", set="circuit", pen=17, vtunnel=True, hero=28, bonus=21, mute=[(1, 3), (1, 32)],
         rows=rows_of(("1", "1-14"), ("2-34", "1,4,7"), ("2-15", "12"), ("22-34", "12"),
                      ("35", "1-14"), ("6", "1-4"), ("14", "1-4"), ("22", "1-4"), ("30", "1-4"),
                      ("3", "4-7"), ("10", "4-7"), ("18", "4-7"), ("26", "4-7"), ("33", "4-7"),
                      ("5", "7-12"), ("12", "0-1"), ("16", "7-10"), ("21", "7-10"), ("25", "7-12"),
                      ("31", "7-12"), ("8", "12-14"), ("28", "12-14"))),
    dict(name="Turntable", set="neon", pen=16, vtunnel=True, hero=30, bonus=20, mute=[(1, 3), (1, 33)],
         rows=rows_of(("1", "1-14"), ("2-34", "1"), ("2-4", "7,13"), ("5", "1-14"), ("6-8", "4,11"),
                      ("9", "4-14"), ("10-26", "4"), ("10-11", "10"), ("12", "7-14"), ("13-23", "7"),
                      ("13-14", "14"), ("14", "4-7"), ("17", "0-4"), ("18", "7-10"), ("21", "4-7"),
                      ("21-22", "12"), ("23", "7-14"), ("24-25", "14"), ("26", "4-14"),
                      ("27-29", "4,11"), ("30", "1-14"), ("31-34", "7,13"), ("35", "1-14"))),
    dict(name="Mixing Desk", set="cable", pen=18, hero=26, bonus=22, mute=[(1, 3), (1, 33)],
         rows=rows_of(("1", "1-14"), ("2-4", "1,5,9,14"), ("5", "1-14"), ("6-8", "3,7,11"),
                      ("9", "1-11"), ("10-12", "1,5,9"), ("13", "0-5,9-14"), ("14-16", "5,10"),
                      ("17", "5-9"), ("18-21", "5"), ("20", "0-5"), ("22", "3-9"), ("23-25", "3,8,12"),
                      ("26", "1-14"), ("27-29", "1,6,10"), ("30", "1-6,10-14"), ("31-34", "1,4,12"),
                      ("35", "1-14"))),
    dict(name="Synth Lab", set="circuit", pen=15, hero=28, bonus=19, mute=[(1, 2), (1, 33)],
         rows=rows_of(("1", "1-5,8-14"), ("2-3", "1,5,8"), ("4", "1-3,5-14"), ("5-6", "3,7,10,13"),
                      ("7", "1-7,10-13"), ("8-9", "1,5,13"), ("10", "1-5,8-13"), ("11-12", "3,8"),
                      ("13", "0-3,8-10"), ("14", "3-7"), ("15-18", "3,7"), ("19", "1-3,7-9"),
                      ("20-21", "1,9"), ("22", "1-5,9-14"), ("23-24", "1,5,12"), ("25", "1-5,8-12"),
                      ("26-27", "3,8"), ("28", "1-8,11-14"), ("29-30", "1,6,11"), ("31", "1-6,9-11"),
                      ("32-34", "1,4,9"), ("35", "1-14"))),
    dict(name="Main Stage", set="neon", pen=16, vtunnel=True, hero=28, bonus=20, mute=[(1, 3), (1, 34)],
         rows=rows_of(("1", "1-14"), ("2-6", "1,6,12"), ("7", "1-14"), ("8-10", "1,5,9,14"),
                      ("11", "1-14"), ("12-14", "4,10"), ("15-16", "4"), ("17", "0-4"), ("18-19", "4"),
                      ("20", "4-9"), ("21-23", "4,7,12"), ("24", "1-14"), ("25-27", "1,5,9,13"),
                      ("28", "1-14"), ("29-31", "3,7,11"), ("32", "1-14"), ("33-34", "1,5,9,13"),
                      ("35", "1-14"))),
]


def parse_span(spec):
    cols = set()
    for part in spec.split(","):
        part = part.strip()
        if not part:
            continue
        if "-" in part:
            a, b = part.split("-")
            cols.update(range(int(a), int(b) + 1))
        else:
            cols.add(int(part))
    return cols


def build(maze):
    """Returns the full grid (list of lists of tile codes) and specials."""
    half = [[WALL] * HALF for _ in range(ROWS)]
    for row, spec in maze["rows"].items():
        for col in parse_span(spec):
            half[row][col] = NOTE
    r = maze["pen"]
    for row in (r - 1, r + 4):
        for col in range(10, 15):
            half[row][col] = FLOOR
    for row in range(r - 1, r + 5):
        half[row][10] = FLOOR
    for col in range(11, 15):
        half[r][col] = WALL
        half[r + 3][col] = WALL
    half[r][14] = DOOR
    for row in (r + 1, r + 2):
        half[row][11] = WALL
        for col in range(12, 15):
            half[row][col] = PEN
    for col, row in maze["mute"]:
        if half[row][col] != NOTE:
            print(f"{maze['name']}: mute button at {col},{row} is not on a corridor")
            continue
        half[row][col] = MUTE
    for c0, r0, c1, r1 in maze.get("bare", []):
        for row in range(r0, r1 + 1):
            for col in range(c0, c1 + 1):
                if half[row][col] == NOTE:
                    half[row][col] = FLOOR
    for row in range(ROWS):
        if half[row][0] != WALL:  # side tunnel: no notes, enemies slow down
            for col in range(0, 3):
                if half[row][col] != WALL:
                    half[row][col] = TUNNEL
    if maze.get("vtunnel"):  # top/bottom tunnel in the centre column
        for row in (0, 1, ROWS - 2, ROWS - 1):
            half[row][14] = TUNNEL
    hero = (14, maze["hero"])
    bonus = (14, maze["bonus"])
    for col, row in (hero, bonus):
        if half[row][col] != WALL:
            half[row][col] = FLOOR
    grid = [row[:] + row[-2::-1] for row in half]
    return grid, dict(hero=hero, bonus=bonus, door=(14, r))


def check(maze, grid):
    name = maze["name"]
    problems = []
    is_open = lambda c, r: grid[r][c % COLS] != WALL
    walk = lambda c, r: grid[r % ROWS][c % COLS] in (FLOOR, NOTE, MUTE, TUNNEL)
    for col in range(COLS):
        if (grid[0][col] != WALL) != (grid[ROWS - 1][col] != WALL):
            problems.append(f"border open at column {col} without its pair")
    for row in range(ROWS):
        if (grid[row][0] != WALL) != (grid[row][COLS - 1] != WALL):
            problems.append(f"border open at row {row} without its pair")
    for row in range(ROWS - 1):
        for col in range(COLS - 1):
            cells = [(col, row), (col + 1, row), (col, row + 1), (col + 1, row + 1)]
            if all(walk(c, r) for c, r in cells):
                problems.append(f"2x2 open at {col},{row}")
    floor = [(c, r) for r in range(ROWS) for c in range(COLS) if walk(c, r)]
    for c, r in floor:
        exits = sum(walk(c + dc, r + dr) for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        if exits < 2:
            problems.append(f"dead end at {c},{r}")
    seen = {floor[0]}
    todo = [floor[0]]
    while todo:
        c, r = todo.pop()
        for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            n = ((c + dc) % COLS, (r + dr) % ROWS)
            if n not in seen and walk(*n):
                seen.add(n)
                todo.append(n)
    if len(seen) != len(floor):
        missing = sorted(set(floor) - seen)[:6]
        problems.append(f"{len(floor) - len(seen)} corridor tiles unreachable, e.g. {missing}")
    door_row = maze["pen"]
    for what in ("hero", "bonus"):
        if not walk(14, maze[what]):
            problems.append(f"{what} at 14,{maze[what]} is not a corridor")
    if not walk(14, door_row - 1):
        problems.append("no corridor above the door")
    if problems:
        print(f"{name}:")
        for p in problems[:30]:
            print("   ", p)
        print(ascii_art(grid))
        return False
    return True


def ascii_art(grid):
    chars = {FLOOR: " ", NOTE: ".", MUTE: "o", WALL: "#", DOOR: "-", PEN: "p", TUNNEL: "="}
    lines = []
    for r, row in enumerate(grid):
        lines.append(f"{r:2d} " + "".join(chars[t] for t in row))
    return "\n".join(lines)


# ---------------------------------------------------------------- art
def rgb565(rgb):
    r, g, b = rgb[:3]
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


class ArtPack:
    def __init__(self):
        self.palettes = []  # tuples of colours (index 1..)
        self.sprites = []  # (name, w, h, palette index, data offset)
        self.data = bytearray()

    def palette_for(self, colours):
        colours = tuple(colours)
        for i, pal in enumerate(self.palettes):
            if len(pal) >= len(colours) and pal[:len(colours)] == colours:
                return i
        self.palettes.append(colours)
        return len(self.palettes) - 1

    def add(self, name, path):
        image = Image.open(path).convert("RGBA")
        w, h = image.size
        colours = []
        idx = []
        for y in range(h):
            for x in range(w):
                p = image.getpixel((x, y))
                if p[3] < 128:
                    idx.append(0)
                    continue
                c = rgb565(p)
                if c not in colours:
                    colours.append(c)
                idx.append(colours.index(c) + 1)
        if len(colours) > 15:
            raise ValueError(f"{path}: {len(colours)} colours, 15 is the limit")
        pal = self.palette_for(colours)
        # remap to the shared palette order (identical prefix, so indexes hold)
        offset = len(self.data)
        stride = (w + 1) // 2
        for y in range(h):
            row = idx[y * w:(y + 1) * w] + [0]
            for x in range(0, w, 2):
                self.data.append((row[x] << 4) | row[x + 1])
        self.sprites.append((name, w, h, pal, offset, stride))
        return len(self.sprites) - 1


SPRITES = []


def art_list():
    names = []
    for d in ("right", "down", "left", "up"):
        for f in range(3):
            names.append((f"HERO_{d.upper()}_{f}", f"hero/spinny_{d}_{f}.png"))
    for f in range(6):
        names.append((f"HERO_DEATH_{f}", f"hero/spinny_death_{f}.png"))
    for enemy in ("screech", "hum", "hiss", "crackle"):
        for d in ("right", "down", "left", "up"):
            for f in range(2):
                names.append((f"{enemy.upper()}_{d.upper()}_{f}", f"enemies/{enemy}_{d}_{f}.png"))
    for f in range(2):
        names.append((f"MUTED_{f}", f"enemies/muted_{f}.png"))
    for f in range(2):
        names.append((f"MUTED_FLASH_{f}", f"enemies/muted_flash_{f}.png"))
    for d in ("right", "down", "left", "up"):
        names.append((f"RETREAT_{d.upper()}", f"enemies/retreat_{d}.png"))
    names.append(("NOTE", "items/note.png"))
    names.append(("MUTE_0", "items/mute_0.png"))
    names.append(("MUTE_1", "items/mute_1.png"))
    for b in ("cassette", "mic", "cd", "metronome", "phones"):
        names.append((f"BONUS_{b.upper()}", f"items/bonus_{b}.png"))
    for t in TILESETS:
        for m in range(16):
            names.append((f"{t.upper()}_WALL_{m}", f"tiles_{t}/wall_{m:02d}.png"))
        names.append((f"{t.upper()}_DOOR", f"tiles_{t}/door.png"))
        names.append((f"{t.upper()}_FLOOR", f"tiles_{t}/floor.png"))
        names.append((f"{t.upper()}_FILL", f"tiles_{t}/fill.png"))
    return names


def c_array(name, ctype, values, per_line=16, fmt="0x{:02X}"):
    lines = [f"static const {ctype} {name}[{len(values)}] = {{"]
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(fmt.format(v) for v in values[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--png", type=Path, help="write a PNG of each maze here")
    args = parser.parse_args()

    ok = True
    built = []
    for maze in MAZES:
        grid, specials = build(maze)
        ok &= check(maze, grid)
        built.append((maze, grid, specials))
    if not ok:
        sys.exit(1)

    pack = ArtPack()
    enum_names = []
    for name, rel in art_list():
        pack.add(name, HERE / "art" / rel)
        enum_names.append(name)

    out = ["/* Generated by make_data.py: do not edit. */", "#pragma once", "", "#include <stdint.h>", ""]
    out.append("enum {")
    for i, name in enumerate(enum_names):
        out.append(f"    SPR_{name} = {i},")
    out.append(f"    SPR_COUNT = {len(enum_names)}")
    out.append("};")
    out.append("")
    flat_pal = []
    pal_start = []
    for pal in pack.palettes:
        pal_start.append(len(flat_pal))
        flat_pal.extend(pal)
    out.append(c_array("ART_PALETTE", "uint16_t", flat_pal, 12, "0x{:04X}"))
    out.append(c_array("ART_PIXELS", "uint8_t", list(pack.data), 20))
    out.append("typedef struct ArtSprite {")
    out.append("    uint8_t w;")
    out.append("    uint8_t h;")
    out.append("    uint16_t palette;")
    out.append("    uint16_t pixels;")
    out.append("} ArtSprite;")
    out.append(f"static const ArtSprite ART_SPRITES[{len(pack.sprites)}] = {{")
    for name, w, h, pal, offset, stride in pack.sprites:
        out.append(f"    {{{w}, {h}, {pal_start[pal]}, {offset}}}, /* {name} */")
    out.append("};")
    out.append("")
    out.append(f"enum {{ MAZE_COUNT = {len(built)}, MAZE_PACKED = {(COLS * ROWS + 1) // 2} }};")
    out.append("typedef struct MazeLevel {")
    out.append("    const char *name;")
    out.append("    uint8_t tileset;")
    out.append("    uint8_t hero_col, hero_row;")
    out.append("    uint8_t bonus_col, bonus_row;")
    out.append("    uint8_t door_col, door_row;")
    out.append("    uint8_t tiles[MAZE_PACKED];")
    out.append("} MazeLevel;")
    out.append("static const MazeLevel MAZES[MAZE_COUNT] = {")
    total_notes = []
    for maze, grid, sp in built:
        flat = [t for row in grid for t in row] + [0]
        packed = [(flat[i] << 4) | flat[i + 1] for i in range(0, COLS * ROWS, 2)]
        total_notes.append(sum(t in (NOTE, MUTE) for t in flat))
        out.append(f"    {{\"{maze['name']}\", {TILESETS.index(maze['set'])}, {sp['hero'][0]}, {sp['hero'][1]}, "
                   f"{sp['bonus'][0]}, {sp['bonus'][1]}, {sp['door'][0]}, {sp['door'][1]},")
        out.append("     {")
        for i in range(0, len(packed), 24):
            out.append("      " + ", ".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
        out.append("     }},")
    out.append("};")
    (HERE / "maze_data.h").write_text("\n".join(out) + "\n")
    print(f"{len(pack.sprites)} sprites, {len(pack.data)} pixel bytes, {len(flat_pal) * 2} palette bytes, "
          f"{len(built)} mazes {len(built) * (COLS * ROWS + 1) // 2} bytes, notes {total_notes}")

    if args.png:
        args.png.mkdir(parents=True, exist_ok=True)
        colours = {FLOOR: (10, 10, 20), NOTE: (80, 200, 230), MUTE: (255, 60, 60), WALL: (200, 160, 60),
                   DOOR: (60, 200, 250), PEN: (40, 40, 60), TUNNEL: (60, 60, 90)}
        for i, (maze, grid, sp) in enumerate(built):
            img = Image.new("RGB", (COLS, ROWS))
            for r in range(ROWS):
                for c in range(COLS):
                    img.putpixel((c, r), colours[grid[r][c]])
            img.putpixel(sp["hero"], (255, 255, 0))
            img.putpixel(sp["bonus"], (255, 0, 255))
            img.resize((COLS * 8, ROWS * 8), Image.NEAREST).save(args.png / f"maze_{i + 1}.png")


if __name__ == "__main__":
    main()
