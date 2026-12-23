import argparse
import json
import struct
import sys
import zlib
from pathlib import Path

MAGIC = b"QZIT"
VERSION = 1
HEADER_SIZE = 44
MAX_QUESTIONS = 1024
MAX_RECORD = 255
CATEGORIES = 6
DIFFICULTIES = {"facile": 0, "media": 1, "difficile": 2}
HERE = Path(__file__).resolve().parent


def drawable(text):
    for char in text:
        code = ord(char)
        if not (32 <= code <= 126 or (160 <= code <= 255 and code != 173)):
            return False
    return True


def load(path):
    questions = json.loads(path.read_text(encoding="utf-8"))
    if not 1 <= len(questions) <= MAX_QUESTIONS:
        raise ValueError(f"{len(questions)} questions: the game takes 1 to {MAX_QUESTIONS}")
    seen_ids = set()
    for item in questions:
        name = item.get("id", "?")
        if name in seen_ids:
            raise ValueError(f"{name}: duplicate id")
        seen_ids.add(name)
        if item.get("cat") not in range(1, CATEGORIES + 1):
            raise ValueError(f"{name}: cat must be 1-{CATEGORIES}")
        if item.get("diff") not in DIFFICULTIES:
            raise ValueError(f"{name}: diff must be one of {sorted(DIFFICULTIES)}")
        answers = item.get("a")
        if not isinstance(answers, list) or len(answers) != 4 or len(set(answers)) != 4:
            raise ValueError(f"{name}: needs 4 different answers")
        for text in [item["q"], *answers]:
            if not text or "\0" in text or not drawable(text):
                raise ValueError(f"{name}: '{text}' has characters the firmware fonts cannot draw")
    return questions


def record(item):
    data = b"".join(text.encode("utf-8") + b"\0" for text in [item["q"], *item["a"]])
    if len(data) > MAX_RECORD:
        raise ValueError(f"{item['id']}: {len(data)} bytes, the game reads at most {MAX_RECORD}")
    return data


def pack(questions):
    ordered = sorted(questions, key=lambda item: item["cat"])
    count = len(ordered)
    meta = bytes(((item["cat"] - 1) << 4) | DIFFICULTIES[item["diff"]] for item in ordered)
    records = [record(item) for item in ordered]
    meta_offset = HEADER_SIZE
    index_offset = meta_offset + count
    index_offset += (-index_offset) % 4
    data_offset = index_offset + 4 * (count + 1)
    offsets = []
    position = data_offset
    for data in records:
        offsets.append(position)
        position += len(data)
    offsets.append(position)
    body = bytearray()
    body += meta
    body += bytes(index_offset - meta_offset - count)
    body += struct.pack(f"<{count + 1}I", *offsets)
    body += b"".join(records)
    first = []
    sizes = []
    for cat in range(1, CATEGORIES + 1):
        members = [i for i, item in enumerate(ordered) if item["cat"] == cat]
        first.append(members[0] if members else 0)
        sizes.append(len(members))
    bank = zlib.crc32(bytes(body)) & 0xFFFFFFFF
    header = MAGIC + struct.pack("<HHIII", VERSION, count, bank, meta_offset, index_offset)
    header += struct.pack(f"<{CATEGORIES}H", *first) + struct.pack(f"<{CATEGORIES}H", *sizes)
    assert len(header) == HEADER_SIZE
    return header + bytes(body)


def unpack(blob):
    if blob[:4] != MAGIC:
        raise ValueError("bad magic")
    _, count, _, meta_offset, index_offset = struct.unpack_from("<HHIII", blob, 4)
    offsets = struct.unpack_from(f"<{count + 1}I", blob, index_offset)
    result = []
    for i in range(count):
        texts = blob[offsets[i]:offsets[i + 1]].split(b"\0")[:-1]
        result.append({"cat": (blob[meta_offset + i] >> 4) + 1, "diff": blob[meta_offset + i] & 15,
                       "q": texts[0].decode("utf-8"), "a": [t.decode("utf-8") for t in texts[1:]]})
    return result


def main():
    parser = argparse.ArgumentParser(description="Pack the Quiz Italia questions into domande.bin")
    parser.add_argument("--input", type=Path, default=HERE / "domande.json")
    parser.add_argument("--output", type=Path, default=HERE / "sd" / "domande.bin")
    parser.add_argument("--check", action="store_true", help="fail if the output is missing or out of date")
    args = parser.parse_args()
    questions = load(args.input)
    blob = pack(questions)
    back = unpack(blob)
    ordered = sorted(questions, key=lambda item: item["cat"])
    for item, copy in zip(ordered, back):
        if item["q"] != copy["q"] or item["a"] != copy["a"] or item["cat"] != copy["cat"]:
            raise ValueError(f"{item['id']}: round trip failed")
    if args.check:
        if not args.output.exists() or args.output.read_bytes() != blob:
            sys.exit(f"{args.output} is out of date: run /usr/bin/python3 {Path(__file__).name}")
        print(f"{args.output.name} is up to date ({len(blob)} bytes, {len(questions)} questions)")
        return
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(blob)
    print(f"wrote {args.output} ({len(blob)} bytes, {len(questions)} questions)")


if __name__ == "__main__":
    main()
