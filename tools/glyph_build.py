import argparse
import math
from pathlib import Path

SAMPLES = 8
LEVELS = 15


def triangle(a, b, c):
    def inside(x, y):
        def side(p, q):
            return (q[0] - p[0]) * (y - p[1]) - (q[1] - p[1]) * (x - p[0])
        s1, s2, s3 = side(a, b), side(b, c), side(c, a)
        return (s1 >= 0 and s2 >= 0 and s3 >= 0) or (s1 <= 0 and s2 <= 0 and s3 <= 0)
    return inside


def polygon(points):
    def inside(x, y):
        hit = False
        for i in range(len(points)):
            x1, y1 = points[i]
            x2, y2 = points[(i + 1) % len(points)]
            if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
                hit = not hit
        return hit
    return inside


def rect(x0, y0, x1, y1):
    return lambda x, y: x0 <= x < x1 and y0 <= y < y1


def segment(x0, y0, x1, y1, width):
    def inside(x, y):
        dx, dy = x1 - x0, y1 - y0
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        return math.hypot(x - x0 - t * dx, y - y0 - t * dy) <= width / 2
    return inside


def arc(cx, cy, inner, outer, start, end):
    def inside(x, y):
        r = math.hypot(x - cx, y - cy)
        a = math.degrees(math.atan2(y - cy, x - cx))
        return inner <= r <= outer and start <= a <= end
    return inside


def rounded_ring(x0, y0, x1, y1, radius, width):
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    bx, by = (x1 - x0) / 2 - radius, (y1 - y0) / 2 - radius

    def inside(x, y):
        qx, qy = abs(x - cx) - bx, abs(y - cy) - by
        d = math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - radius
        return abs(d) <= width / 2
    return inside


def union(*shapes):
    return lambda x, y: any(s(x, y) for s in shapes)


def minus(shape, *holes):
    return lambda x, y: shape(x, y) and not any(h(x, y) for h in holes)


def scaled(shape, sx, sy):
    return lambda x, y: shape(x / sx, y / sy)


def mirror(shape, width):
    return lambda x, y: shape(width - x, y)


STROKE = 1.7
NEXT = union(triangle((1, 1.5), (6.5, 6), (1, 10.5)), triangle((6.5, 1.5), (12, 6), (6.5, 10.5)),
             rect(11.6, 1.5, 13.4, 10.5))
REPEAT = union(
    minus(rounded_ring(1.3, 2.6, 12.7, 9.6, 2.6, STROKE), rect(8.6, 0, 14, 5.2), rect(0, 7, 5.4, 12)),
    triangle((8.2, 0.2), (11.6, 2.6), (8.2, 5.0)),
    triangle((5.8, 7.2), (2.4, 9.6), (5.8, 12.0)))
STATUS_PLAY = triangle((0.6, 0.3), (15.0, 7.0), (0.6, 13.7))
STATUS_PAUSE = union(rect(2.0, 0.5, 6.5, 13.5), rect(8.5, 0.5, 13.0, 13.5))
RUNE = 2.1
STATUS_BLUETOOTH = union(
    segment(5, 1.0, 5, 13.0, RUNE), segment(5, 1.0, 8.4, 4.1, RUNE), segment(8.4, 4.1, 1.8, 10.2, RUNE),
    segment(5, 13.0, 8.4, 9.9, RUNE), segment(8.4, 9.9, 1.8, 3.8, RUNE))

SHUFFLE = union(
    segment(0.8, 3, 4, 3, STROKE), segment(4, 3, 9, 9, STROKE), segment(9, 9, 10.5, 9, STROKE),
    segment(0.8, 9, 4, 9, STROKE), segment(4, 9, 9, 3, STROKE), segment(9, 3, 10.5, 3, STROKE),
    triangle((10, 0.4), (13.6, 3), (10, 5.6)), triangle((10, 6.4), (13.6, 9), (10, 11.6)))
REPEAT_ONE = union(REPEAT, rect(6.3, 4.4, 7.9, 8.0), rect(5.4, 4.4, 6.4, 5.4))
MODE_SCALE = (20 / 14, 14 / 12)
VOLUME_SPEAKER = union(rect(0.5, 4.6, 3.4, 9.4),
                       polygon([(3.4, 4.6), (7.6, 1.2), (7.6, 12.8), (3.4, 9.4)]))

GLYPHS = [
    ("PLAY", 14, 12, triangle((3.5, 1), (12, 6), (3.5, 11))),
    ("PAUSE", 14, 12, union(rect(3.5, 1.5, 6.3, 10.5), rect(7.9, 1.5, 10.7, 10.5))),
    ("NEXT", 14, 12, NEXT),
    ("PREVIOUS", 14, 12, mirror(NEXT, 14)),
    ("SPEAKER", 14, 12, union(rect(1, 4, 4, 8), polygon([(4, 4), (7.6, 1), (7.6, 11), (4, 8)]),
                              arc(7.4, 6, 2.0, 3.7, -55, 55), arc(7.4, 6, 4.6, 6.3, -58, 58))),
    ("SHUFFLE", 14, 12, SHUFFLE),
    ("REPEAT", 14, 12, REPEAT),
    ("REPEAT_ONE", 14, 12, REPEAT_ONE),
    ("MODE_SHUFFLE", 20, 14, scaled(SHUFFLE, *MODE_SCALE)),
    ("MODE_REPEAT", 20, 14, scaled(REPEAT, *MODE_SCALE)),
    ("MODE_REPEAT_ONE", 20, 14, scaled(REPEAT_ONE, *MODE_SCALE)),
    ("BAR_LEFT", 2, 17, union(rect(0, 0, 0.55, 17), rect(1, 0, 1.15, 17))),
    ("BAR_RIGHT", 2, 17, union(rect(1.45, 0, 2, 17), rect(0.85, 0, 1, 17))),
    ("SCRUBBER", 11, 11, polygon([(5.5, 0.3), (10.7, 5.5), (5.5, 10.7), (0.3, 5.5)])),
    ("STATUS_PLAY", 15, 14, STATUS_PLAY),
    ("STATUS_PAUSE", 15, 14, STATUS_PAUSE),
    ("STATUS_BLUETOOTH", 10, 14, STATUS_BLUETOOTH),
    ("VOLUME_LOW", 9, 14, VOLUME_SPEAKER),
    ("VOLUME_HIGH", 19, 14, union(VOLUME_SPEAKER, arc(7.2, 7, 2.6, 4.2, -50, 50),
                                  arc(7.2, 7, 5.6, 7.2, -52, 52), arc(7.2, 7, 8.6, 10.2, -54, 54))),
]


def coverage(shape, width, height):
    levels = []
    for py in range(height):
        for px in range(width):
            hits = 0
            for sy in range(SAMPLES):
                for sx in range(SAMPLES):
                    if shape(px + (sx + 0.5) / SAMPLES, py + (sy + 0.5) / SAMPLES):
                        hits += 1
            levels.append((hits * LEVELS + SAMPLES * SAMPLES // 2) // (SAMPLES * SAMPLES))
    return levels


def emit(name, width, height, levels):
    if len(levels) % 2:
        levels = levels + [0]
    packed = [levels[i] << 4 | levels[i + 1] for i in range(0, len(levels), 2)]
    lines = [f"static const uint8_t {name}_ALPHA[] = {{"]
    for i in range(0, len(packed), 12):
        lines.append("    " + " ".join(f"0x{b:02X}," for b in packed[i:i + 12]))
    lines.append("};")
    lines.append(f"const GlyphMask GLYPH_{name} = {{{width}, {height}, {name}_ALPHA}};")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", required=True)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    parts = ['#include "ui/glyphs.h"', ""]
    for name, width, height, shape in GLYPHS:
        parts.append(emit(name, width, height, coverage(shape, width, height)))
        parts.append("")
    text = "\n".join(parts)
    path = Path(args.output)
    if args.check:
        raise SystemExit(0 if path.read_text() == text else 1)
    path.write_text(text)


if __name__ == "__main__":
    main()
