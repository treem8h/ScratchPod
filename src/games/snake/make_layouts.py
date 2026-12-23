"""Draw the 8 Maze-mode layouts of Cable Snake and write layouts.h + layouts.txt.

    /usr/bin/python3 src/games/snake/make_layouts.py

Each layout is 29 x 36 cells. The snake starts in column 14 near the bottom
heading up, so column 14 from row 19 down stays free. Cells that the start
cannot reach are filled in, so food never spawns in a closed pocket.
"""
import math
from pathlib import Path

COLS, ROWS = 29, 36
START_COL, RUNWAY_TOP = 14, 19
HERE = Path(__file__).resolve().parent


class Grid:
    def __init__(self):
        self.cells = [[False] * COLS for _ in range(ROWS)]

    def set(self, c, r, on=True):
        if 0 <= c < COLS and 0 <= r < ROWS:
            self.cells[r][c] = on

    def rect(self, c0, r0, c1, r1, on=True):
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                self.set(c, r, on)

    def box(self, c0, r0, c1, r1):
        self.rect(c0, r0, c1, r0)
        self.rect(c0, r1, c1, r1)
        self.rect(c0, r0, c0, r1)
        self.rect(c1, r0, c1, r1)

    def ring(self, cx, cy, radius, width=0.75, keep=lambda a: True):
        for r in range(ROWS):
            for c in range(COLS):
                d = math.hypot(c - cx, r - cy)
                a = math.degrees(math.atan2(r - cy, c - cx)) % 360
                if abs(d - radius) <= width and keep(a):
                    self.set(c, r)

    def disc(self, cx, cy, radius):
        for r in range(ROWS):
            for c in range(COLS):
                if math.hypot(c - cx, r - cy) <= radius:
                    self.set(c, r)

    def line(self, c0, r0, c1, r1, thick=0):
        steps = max(abs(c1 - c0), abs(r1 - r0)) * 2 + 1
        for i in range(steps + 1):
            t = i / steps
            c = round(c0 + (c1 - c0) * t)
            r = round(r0 + (r1 - r0) * t)
            self.rect(c, r, c + thick, r + thick)


def mixer():
    g = Grid()
    for i, c in enumerate((3, 8, 20, 25)):
        g.rect(c, 4, c, 18)
        cap = (13, 7, 10, 15)[i]
        g.rect(c - 1, cap, c + 1, cap + 1)
    for r in (4, 9, 14):
        g.rect(13, r, 15, r + 1)
    g.rect(4, 26, 11, 26)
    g.rect(17, 26, 24, 26)
    g.rect(7, 25, 8, 27)
    return g


def speakers():
    g = Grid()
    for c0 in (2, 17):
        c1 = c0 + 9
        g.box(c0, 3, c1, 31)
        g.rect(c0, 16, c0, 18, False)
        g.rect(c1, 16, c1, 18, False)
        g.rect(c0 + 4, 3, c0 + 5, 3, False)
        g.rect(c0 + 4, 31, c0 + 5, 31, False)
        cx = c0 + 4.5
        g.disc(cx, 8.5, 1.6)
        g.ring(cx, 24, 3.0, 0.5, keep=lambda a: not (a < 25 or a > 335 or 155 < a < 205))
        g.rect(c0 + 4, 23, c0 + 5, 24)
    return g


def vinyl():
    g = Grid()
    g.ring(14, 13, 12.0, 0.6, keep=lambda a: not (75 < a < 105 or 255 < a < 285 or a < 10 or a > 350 or 170 < a < 190))
    g.ring(14, 13, 7.5, 0.6, keep=lambda a: not (78 < a < 102 or 0 <= a < 15 or a > 345 or 165 < a < 195))
    g.rect(13, 12, 15, 14)
    g.line(27, 1, 23, 12)
    g.rect(22, 12, 23, 13)
    return g


def headphones():
    g = Grid()
    g.ring(14, 17, 10.5, 0.6, keep=lambda a: 190 < a < 350)
    g.rect(1, 15, 5, 25)
    g.rect(23, 15, 27, 25)
    g.rect(1, 15, 1, 15, False)
    g.rect(27, 15, 27, 15, False)
    g.rect(1, 25, 1, 25, False)
    g.rect(27, 25, 27, 25, False)
    g.rect(3, 26, 3, 30)
    g.rect(25, 26, 25, 30)
    return g


def cassette():
    g = Grid()
    g.box(2, 4, 26, 24)
    g.rect(2, 12, 2, 15, False)
    g.rect(26, 12, 26, 15, False)
    g.rect(13, 4, 15, 4, False)
    g.rect(12, 24, 16, 24, False)
    for cx in (8.0, 20.0):
        g.ring(cx, 12, 3.2, 0.5, keep=lambda a: not (70 < a < 110))
        g.set(round(cx), 12)
    g.rect(8, 20, 11, 20)
    g.rect(17, 20, 20, 20)
    return g


def equalizer():
    g = Grid()
    for i, c in enumerate((2, 5, 8, 11, 17, 20, 23, 26)):
        top = 3 + round(6 + 5 * math.sin(i * 0.9))
        g.rect(c, 0, c, top)
        bottom = 35 - round(4 + 3 * math.cos(i * 1.3))
        if c not in (11, 17):
            g.rect(c, bottom, c, 35)
    return g


def piano():
    g = Grid()
    for c in (2, 6, 13, 17, 21):
        g.rect(c, 0, c + 1, 9)
    g.rect(0, 16, 9, 16)
    g.rect(19, 16, 28, 16)
    for c in (3, 7, 11, 17, 21, 25):
        g.rect(c, 27, c, 35)
    return g


def notes():
    g = Grid()
    for cx, cy, top in ((6.5, 26.5, 8), (21.5, 22.5, 4)):
        for r in range(ROWS):
            for c in range(COLS):
                if ((c - cx) / 2.6) ** 2 + ((r - cy) / 1.7) ** 2 <= 1.0:
                    g.set(c, r)
        stem = round(cx + 2)
        g.rect(stem, top, stem, round(cy))
    g.line(9, 8, 24, 4, thick=1)
    return g


LAYOUTS = [("Mixer", mixer), ("Speakers", speakers), ("Vinyl", vinyl), ("Headphones", headphones),
           ("Cassette", cassette), ("Equalizer", equalizer), ("Keys", piano), ("Beamed notes", notes)]


def close_pockets(g):
    seen = [[False] * COLS for _ in range(ROWS)]
    stack = [(START_COL, ROWS - 3)]
    while stack:
        c, r = stack.pop()
        if not (0 <= c < COLS and 0 <= r < ROWS) or seen[r][c] or g.cells[r][c]:
            continue
        seen[r][c] = True
        stack += [(c + 1, r), (c - 1, r), (c, r + 1), (c, r - 1)]
    filled = 0
    for r in range(ROWS):
        for c in range(COLS):
            if not g.cells[r][c] and not seen[r][c]:
                g.cells[r][c] = True
                filled += 1
    return filled


def main():
    rows_c, text = [], []
    for name, draw in LAYOUTS:
        g = draw()
        for r in range(RUNWAY_TOP, ROWS):
            assert not g.cells[r][START_COL], (name, r)
        filled = close_pockets(g)
        walls = sum(map(sum, g.cells))
        text.append("%s (%d walls, %d pocket cells filled)" % (name, walls, filled))
        text += ["".join("#" if on else "." for on in row) for row in g.cells]
        text.append("")
        words = [sum(1 << c for c in range(COLS) if row[c]) for row in g.cells]
        rows_c.append("    {" + ", ".join("0x%07X" % w for w in words) + "},")
    out = ["#pragma once", "", "#include <stdint.h>", "",
           "enum { SNAKE_LAYOUTS = %d };" % len(LAYOUTS), "",
           "static const char *const LAYOUT_NAMES[SNAKE_LAYOUTS] = {" + ", ".join('"%s"' % n for n, _ in LAYOUTS) + "};", "",
           "static const uint32_t LAYOUTS[SNAKE_LAYOUTS][%d] = {" % ROWS] + rows_c + ["};", ""]
    (HERE / "layouts.h").write_text("\n".join(out))
    (HERE / "layouts.txt").write_text("\n".join(text))
    print("\n".join(text))


if __name__ == "__main__":
    main()
