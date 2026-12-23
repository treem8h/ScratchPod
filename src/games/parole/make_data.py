import argparse
import hashlib
import random
import struct
import sys
import unicodedata
from collections import Counter
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.exit("make_data.py needs Pillow: run it with /usr/bin/python3 on macOS")

SOURCE_COMMIT = "2951524b6d5b67986f542937cef16a54af63ff84"
SOURCE_URL = "https://raw.githubusercontent.com/napolux/paroleitaliane/" + SOURCE_COMMIT + "/paroleitaliane/"
WORD_FILES = ["280000_parole_italiane.txt", "1000_parole_italiane_comuni.txt"]
SEED_FILES = ["60000_parole_italiane.txt", "1000_parole_italiane_comuni.txt"]
BAD_FILE = "lista_badwords.txt"
MIN_LEN = 3
MAX_LEN = 7
SEED_LETTERS_FORBIDDEN = set("JKWXYH")
SEED_MIN_ANSWERS = 20
SEED_MAX_ANSWERS = 150
TILE_W = 24
TILE_H = 26
LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
LIT_RAMP = [
    (200, 90, 10), (115, 58, 11), (169, 86, 17), (218, 112, 26), (226, 118, 28), (232, 121, 29),
    (236, 126, 36), (241, 129, 38), (245, 133, 42), (247, 135, 44), (249, 137, 46), (252, 141, 50),
    (255, 186, 130), (255, 186, 130), (30, 16, 4),
]


def fold(word):
    decomposed = unicodedata.normalize("NFD", word.strip().upper())
    return "".join(c for c in decomposed if unicodedata.category(c) != "Mn")


def load(path):
    with open(path, encoding="utf-8") as handle:
        return {fold(line) for line in handle if line.strip()}


def playable(word):
    return MIN_LEN <= len(word) <= MAX_LEN and word.isascii() and word.isalpha() and word.isupper()


def encode(word):
    value = 0
    for i in range(8):
        value = (value << 5) | (ord(word[i]) - 64 if i < len(word) else 0)
    return value.to_bytes(5, "big")


def build_words(source):
    bad = load(source / BAD_FILE)
    words = set()
    for name in WORD_FILES:
        words |= {w for w in load(source / name) if playable(w)}
    return sorted(words - bad), bad


def build_seeds(source, words, bad):
    anagrams = Counter("".join(sorted(w)) for w in words)
    candidates = set()
    known = set(words)
    for name in SEED_FILES:
        candidates |= {w for w in load(source / name) if len(w) == MAX_LEN and w in known}
    candidates = sorted(c for c in candidates - bad if not set(c) & SEED_LETTERS_FORBIDDEN)
    seeds = []
    for seed in candidates:
        keys = set()
        for mask in range(1, 1 << MAX_LEN):
            picked = [seed[i] for i in range(MAX_LEN) if mask >> i & 1]
            if len(picked) >= MIN_LEN:
                keys.add("".join(sorted(picked)))
        count = sum(anagrams[k] for k in keys)
        if SEED_MIN_ANSWERS <= count <= SEED_MAX_ANSWERS:
            seeds.append((seed, count))
    return sorted(seeds, key=lambda s: hashlib.sha256(s[0].encode()).digest())


def write_dictionary(words, path):
    starts = []
    index = 0
    for letter in LETTERS:
        starts.append(index)
        while index < len(words) and words[index][0] == letter:
            index += 1
    starts.append(len(words))
    header = b"PIGD" + struct.pack("<III", len(words), 16 + 27 * 4, 1)
    body = b"".join(encode(w) for w in words)
    path.write_bytes(header + struct.pack("<27I", *starts) + body)


def write_seeds(seeds, path):
    path.write_bytes(b"PIGS" + struct.pack("<I", len(seeds)) + b"".join(encode(s) for s, _ in seeds))


def rgb565(color):
    red, green, blue = color[:3]
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3)


def tile_entry(pixels):
    palette = [None]
    indexes = []
    for color in pixels:
        if color is None:
            indexes.append(0)
            continue
        value = rgb565(color)
        if value not in palette:
            palette.append(value)
        indexes.append(palette.index(value))
    if len(palette) > 16:
        raise ValueError("tile has more than 15 colours")
    words = [0] + palette[1:] + [0] * (16 - len(palette))
    packed = bytes((indexes[i] << 4) | indexes[i + 1] for i in range(0, len(indexes), 2))
    return struct.pack("<16H", *words) + packed


def read_tile(path):
    image = Image.open(path).convert("RGBA")
    if image.size != (TILE_W, TILE_H):
        raise ValueError(f"{path} is not {TILE_W}x{TILE_H}")
    return [p[:3] if p[3] >= 128 else None for p in image.getdata()]


def lit_tile(pixels):
    ramp = sorted({p for p in pixels if p is not None}, key=lambda c: (sum(c), c))
    if len(ramp) != len(LIT_RAMP):
        ramp_index = {c: min(len(LIT_RAMP) - 1, i * len(LIT_RAMP) // len(ramp)) for i, c in enumerate(ramp)}
    else:
        ramp_index = {c: i for i, c in enumerate(ramp)}
    return [None if p is None else LIT_RAMP[ramp_index[p]] for p in pixels]


def write_tiles(art, path):
    normal = [read_tile(art / "rack" / f"{letter}.png") for letter in LETTERS]
    lit = [lit_tile(t) for t in normal]
    header = b"PIGT" + struct.pack("<HHI", TILE_W, TILE_H, len(normal) + len(lit))
    path.write_bytes(header + b"".join(tile_entry(t) for t in normal + lit))


def main():
    parser = argparse.ArgumentParser(description="Build the Parole in Giro dictionary, seeds and tiles")
    parser.add_argument("--source", type=Path, required=True, help="folder with the napolux/paroleitaliane files")
    parser.add_argument("--art", type=Path, default=Path(__file__).parent / "art")
    parser.add_argument("--output", type=Path, default=Path(__file__).parent / "sd")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    words, bad = build_words(args.source)
    seeds = build_seeds(args.source, words, bad)
    write_dictionary(words, args.output / "parole.bin")
    write_seeds(seeds, args.output / "seeds.bin")
    write_tiles(args.art, args.output / "tiles.bin")
    lengths = Counter(len(w) for w in words)
    print(f"words {len(words)} by length {dict(sorted(lengths.items()))}")
    print(f"seeds {len(seeds)}, answers per seed {min(c for _, c in seeds)}-{max(c for _, c in seeds)}")
    print(f"source {SOURCE_URL}")
    random.seed(1)
    print("sample seeds", [s for s, _ in random.sample(seeds, 12)])


if __name__ == "__main__":
    main()
