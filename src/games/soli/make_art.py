"""Turn the Solitario PNG parts in art/ into compact C tables (art.h).

Run: /usr/bin/python3 src/games/soli/make_art.py
One-colour parts become bitmaps (MSB = left pixel) that the game tints at run
time; the card back and the court panels (cut from the J/Q/K cards) become 4-bit palette images. The
script also rebuilds a few whole cards from the parts, the way soli.c does,
and checks them against the reference PNGs.
"""
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ART = HERE / "art"
SUITS = ["hearts", "diamonds", "clubs", "spades"]
RANKS = ["A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"]
CW, CH = 30, 42
PANEL = (6, 14, 24, 34)


def load(name):
    return Image.open(ART / f"{name}.png").convert("RGBA")


def rgb565(c):
    return ((c[0] & 0xF8) << 8) | ((c[1] & 0xFC) << 3) | (c[2] >> 3)


def bits(image, width=None):
    w, h = image.size
    rows = []
    for y in range(h):
        value = 0
        for x in range(w):
            if image.getpixel((x, y))[3] >= 128:
                value |= 1 << (w - 1 - x)
        rows.append(value)
    return rows


def panel(suit, rank):
    """The court panel without the corner suit that overlaps its bottom-left corner."""
    img = load(f"{suit}_{rank}").crop(PANEL)
    frame, tint = img.getpixel((0, 0)), img.getpixel((1, 1))
    for x in range(3):
        img.putpixel((x, 18), frame if x == 0 else tint)
        img.putpixel((x, 19), frame)
    return img


def palette_image(image):
    w, h = image.size
    colours = []
    data = []
    for y in range(h):
        for x in range(w):
            p = image.getpixel((x, y))
            if p[3] < 128:
                data.append(0)
                continue
            key = rgb565(p)
            if key not in colours:
                colours.append(key)
            data.append(colours.index(key) + 1)
    if len(colours) > 15:
        raise ValueError("more than 15 colours")
    packed = []
    for i in range(0, len(data), 2):
        packed.append((data[i] << 4) | (data[i + 1] if i + 1 < len(data) else 0))
    return [0] + colours + [0] * (15 - len(colours)), packed


def c_array(kind, name, values, per_line=12, fmt="0x{:X}"):
    lines = [f"static const {kind} {name}[{len(values)}] = {{"]
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(fmt.format(v) for v in values[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    out = ["#pragma once", "", "#include <stdint.h>", ""]
    ranks = []
    widths = []
    for r in RANKS:
        img = load(f"rank_red_{r}")
        widths.append(img.size[0])
        ranks.extend(bits(img))
    out.append(c_array("uint16_t", "ART_RANK", ranks))
    out.append(c_array("uint8_t", "ART_RANK_W", widths, fmt="{}"))
    small = []
    pip = []
    big = []
    for s in SUITS:
        small.extend(bits(load(f"suit_small_{s}")))
        pip.extend(bits(load(f"pip_{s}")))
        big.extend(bits(load(f"pip_big_{s}")))
    out.append(c_array("uint8_t", "ART_SUIT", small))
    out.append(c_array("uint16_t", "ART_PIP", pip))
    out.append(c_array("uint16_t", "ART_PIP_BIG", big))
    slots = []
    for name in [f"slot_foundation_{s}" for s in SUITS] + ["slot_tableau", "slot_stock", "slot_waste"]:
        slots.extend(bits(load(name)))
    out.append(c_array("uint32_t", "ART_SLOT", slots, per_line=8))
    palettes = []
    pixels = []
    for rank in ("J", "Q", "K"):
        for suit in ("hearts", "clubs"):
            pal, data = palette_image(panel(suit, rank))
            palettes.extend(pal)
            pixels.extend(data)
    out.append(c_array("uint16_t", "ART_EMBLEM_PAL", palettes, per_line=8, fmt="0x{:04X}"))
    out.append(c_array("uint8_t", "ART_EMBLEM", pixels, per_line=16, fmt="0x{:02X}"))
    pal, data = palette_image(load("back_blue"))
    out.append(c_array("uint16_t", "ART_BACK_PAL", pal, per_line=8, fmt="0x{:04X}"))
    out.append(c_array("uint8_t", "ART_BACK", data, per_line=16, fmt="0x{:02X}"))
    (HERE / "art.h").write_text("\n".join(out) + "\n")
    print(f"wrote {HERE / 'art.h'}: {len(ranks) * 2 + len(small) + len(pip) * 2 + len(big) * 2 + len(slots) * 4 + len(palettes) * 2 + len(pixels) + len(pal) * 2 + len(data) + 13} bytes of tables")
    verify()


def compose(rank, suit):
    """The same layout soli.c draws, rebuilt from the parts."""
    red = suit in ("hearts", "diamonds")
    ink = (212, 28, 44) if red else (26, 26, 34)
    paper, edge, dark, foot = (250, 249, 244), (120, 124, 140), (90, 94, 108), (222, 220, 212)
    img = Image.new("RGBA", (CW, CH), (0, 0, 0, 0))
    for y in range(CH):
        for x in range(CW):
            if (x in (0, CW - 1)) and (y in (0, CH - 1)):
                continue
            c = paper
            if y == 0 or x == 0:
                c = edge
            elif y == CH - 1 or x == CW - 1:
                c = dark
            elif y == CH - 2:
                c = foot
            img.putpixel((x, y), c + (255,))

    def stamp(part, x0, y0, colour, flip=False):
        p = load(part)
        w, h = p.size
        for y in range(h):
            for x in range(w):
                sx, sy = (w - 1 - x, h - 1 - y) if flip else (x, y)
                if p.getpixel((sx, sy))[3] >= 128:
                    img.putpixel((x0 + x, y0 + y), colour + (255,))

    rw = load(f"rank_red_{rank}").size[0]
    stamp(f"rank_red_{rank}", 2, 2, ink)
    stamp(f"suit_small_{suit}", CW - 9, 2, ink)
    stamp(f"rank_red_{rank}", CW - 2 - rw, CH - 10, ink, flip=True)
    if rank in ("J", "Q", "K"):
        img.paste(panel("hearts" if red else "clubs", rank), PANEL[:2])
        stamp(f"suit_small_{suit}", 2, CH - 10, ink)
    elif rank == "A":
        stamp(f"pip_big_{suit}", 7, 15, ink)
    else:
        stamp(f"pip_{suit}", 9, 18, ink)
        stamp(f"suit_small_{suit}", 2, CH - 10, ink)
    return img


def verify():
    for name in ("hearts_K", "spades_10", "clubs_A", "diamonds_Q", "clubs_J", "hearts_J", "clubs_K"):
        suit, rank = name.split("_")
        made = compose(rank, suit)
        ref = load(name)
        bad = sum(1 for y in range(CH) for x in range(CW)
                  if (made.getpixel((x, y))[3] >= 128) != (ref.getpixel((x, y))[3] >= 128)
                  or (ref.getpixel((x, y))[3] >= 128 and rgb565(made.getpixel((x, y))) != rgb565(ref.getpixel((x, y)))))
        print(f"  {name}: {'matches' if bad == 0 else f'{bad} pixels differ'}")
        if bad:
            raise SystemExit(1)


if __name__ == "__main__":
    main()
