import sys
from PIL import Image, ImageDraw

SIZE = 32
SCALE = 8
BIG = SIZE * SCALE


def canvas(size=BIG):
    image = Image.new("L", (size, size), 0)
    return image, ImageDraw.Draw(image)


def s(value):
    return int(round(value * SCALE))


def rune(d, scale, stem, top, bottom, upper, lower, right, left, width):
    def p(x, y):
        return (int(round(x * scale)), int(round(y * scale)))
    w = max(1, int(round(width * scale)))
    d.line([p(stem, top), p(stem, bottom)], fill=255, width=w)
    d.line([p(left, upper), p(right, lower), p(stem, bottom)], fill=255, width=w, joint="curve")
    d.line([p(left, lower), p(right, upper), p(stem, top)], fill=255, width=w, joint="curve")


def bluetooth():
    image, d = canvas()
    rune(d, SCALE, 16, 3.5, 28.5, 10, 22, 22.5, 9.5, 2.4)
    return image


def headphones():
    image, d = canvas()
    d.arc([s(5), s(4), s(27), s(28)], 180, 360, fill=255, width=s(2.4))
    d.rectangle([s(5), s(16), s(7.4), s(20)], fill=255)
    d.rectangle([s(24.6), s(16), s(27), s(20)], fill=255)
    d.rounded_rectangle([s(3.5), s(18), s(9.5), s(28)], s(2), fill=255)
    d.rounded_rectangle([s(22.5), s(18), s(28.5), s(28)], s(2), fill=255)
    return image


def check():
    image, d = canvas()
    d.line([s(6), s(16.5), s(13), s(23.5), s(26.5), s(9)], fill=255, width=s(2.6), joint="curve")
    return image


GLYPHS = [("HEADPHONES", headphones), ("BLUETOOTH", bluetooth), ("CHECK", check)]


def bits_of(image):
    small = image.resize((SIZE, SIZE), Image.BOX)
    rows = []
    for y in range(SIZE):
        bits = 0
        for x in range(SIZE):
            if small.getpixel((x, y)) >= 128:
                bits |= 1 << x
        rows.append(bits)
    return rows


def main(path):
    lines = ["#pragma once", "", "#include <stdint.h>", "",
             "enum { HUD_GLYPH_SIZE = %d, HUD_GLYPH_COUNT = %d };" % (SIZE, len(GLYPHS)), "",
             "static const uint32_t HUD_GLYPHS[HUD_GLYPH_COUNT][HUD_GLYPH_SIZE] = {"]
    for name, make in GLYPHS:
        lines.append("    {" + ", ".join("0x%08Xu" % row for row in bits_of(make())) + "},")
    lines.append("};")
    open(path, "w").write("\n".join(lines) + "\n")


main(sys.argv[1])
