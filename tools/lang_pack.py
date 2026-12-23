import argparse
import struct
import sys
from pathlib import Path

MAGIC = 0x474E414C
HEADER_BYTES = 16
CAPACITY = 7168
FNV_START = 2166136261
FNV_PRIME = 16777619
CRC_POLYNOMIAL = 0x04C10DB7


def fnv1a(data):
    value = FNV_START
    for byte in data:
        value = ((value ^ byte) * FNV_PRIME) & 0xFFFFFFFF
    return value


def image_crc(data):
    crc = 0
    for byte in data:
        crc ^= byte << 24
        for _ in range(8):
            crc = ((crc << 1) ^ CRC_POLYNOMIAL) if crc & 0x80000000 else crc << 1
            crc &= 0xFFFFFFFF
    return crc


def unescape(text):
    out = []
    index = 0
    while index < len(text):
        char = text[index]
        if char == "\\" and index + 1 < len(text):
            index += 1
            out.append({"n": "\n", "t": "\t", "\\": "\\"}.get(text[index], text[index]))
        else:
            out.append(char)
        index += 1
    return "".join(out)


def read_table(path):
    pairs = []
    for number, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), start=1):
        if not line.strip():
            continue
        fields = line.split("\t")
        if len(fields) != 2:
            raise SystemExit(f"{path}:{number}: expected English<TAB>translation")
        pairs.append((unescape(fields[0]), unescape(fields[1])))
    return pairs


def elf_section(path, wanted):
    data = Path(path).read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise SystemExit(f"{path}: not a 32-bit ELF file")
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    def header(index):
        return struct.unpack_from("<IIIIIIIIII", data, shoff + index * shentsize)
    names = header(shstrndx)
    for index in range(shnum):
        fields = header(index)
        start = names[4] + fields[0]
        name = data[start:data.index(b"\0", start)].decode()
        if name == wanted:
            return data[fields[4]:fields[4] + fields[5]]
    raise SystemExit(f"{path}: no {wanted} section")


def build(pairs):
    entries = {}
    for english, translated in pairs:
        key = fnv1a(english.encode("utf-8"))
        if key in entries and entries[key][0] != english:
            raise SystemExit(f"hash collision: {english!r} and {entries[key][0]!r}")
        entries[key] = (english, translated)
    keys = sorted(entries)
    texts_at = HEADER_BYTES + 4 + len(keys) * 6
    blob = bytearray()
    offsets = []
    placed = {}
    for key in keys:
        text = entries[key][1].encode("utf-8") + b"\0"
        if text not in placed:
            placed[text] = texts_at + len(blob)
            blob += text
        offsets.append(placed[text])
    if offsets and max(offsets) > 0xFFFF:
        raise SystemExit("pack too large for 16-bit offsets")
    body = struct.pack("<I", len(keys)) + struct.pack(f"<{len(keys)}I", *keys)
    body += struct.pack(f"<{len(keys)}H", *offsets) + bytes(blob)
    size = HEADER_BYTES + len(body)
    size += (-size) % 4
    body += bytes(size - HEADER_BYTES - len(body))
    return struct.pack("<IIII", MAGIC, size, image_crc(body), 0) + body


def check_against(pairs, code):
    missing = [english for english, _ in pairs if english.encode("utf-8") + b"\0" not in code]
    for english in missing:
        print(f"not in the firmware: {english!r}", file=sys.stderr)
    return not missing


def main():
    parser = argparse.ArgumentParser(description="Build a ScratchPod language pack")
    parser.add_argument("--table", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--elf", help="firmware ELF whose .code must hold every English string")
    arguments = parser.parse_args()
    pairs = read_table(arguments.table)
    if arguments.elf and not check_against(pairs, elf_section(arguments.elf, ".code")):
        raise SystemExit("the table has strings the firmware no longer uses")
    pack = build(pairs)
    if len(pack) > CAPACITY:
        raise SystemExit(f"pack is {len(pack)} bytes, the firmware holds {CAPACITY}")
    Path(arguments.output).write_bytes(pack)
    print(f"{arguments.output}: {len(pairs)} strings, {len(pack)} of {CAPACITY} bytes")


if __name__ == "__main__":
    main()
