"""Build and validate the XL/XE executable and its load order."""

from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
PROGRAM = BUILD / "ROFK.XEX"
PLAYER = ROOT / "release" / "raid-on-fort-knox-atari-1.0.zip"
PROGRAM_SHA256 = "824f885a5c39d63ed27976f06b487cf5dd3dba0c9a3d9e80f52a15d1a1e9b9a1"
HEADER = b"\xff\xff"
INIT = 0x0600
INITAD = 0x02E2
RUNAD = 0x02E0
START = 0x2000
BASIC_OFF = bytes.fromhex(
    "AD 01 D3 09 02 8D 01 D3 "  # Set bit 1 of PORTB to expose RAM at $A000.
    "A9 01 8D F8 03 60"  # Set BASICF and return to the loader.
)


def symbols():
    entries = (BUILD / "game.lbl").read_text(encoding="ascii").splitlines()
    return {name[1:]: int(address, 16) for _, address, name in map(str.split, entries)}


def segment(start, data):
    return pack("<HH", start, start + len(data) - 1) + data


def segments(data):
    """Read an XEX in load order. Each end address is inclusive."""
    if not data.startswith(HEADER):
        raise ValueError("Missing XEX signature")
    blocks = []
    pos = 0
    while pos < len(data):
        if data[pos : pos + 2] == HEADER:
            pos += 2
        if pos + 4 > len(data):
            raise ValueError("Incomplete XEX segment header")
        start, end = unpack_from("<HH", data, pos)
        pos += 4
        size = end - start + 1
        if size <= 0 or pos + size > len(data):
            raise ValueError(f"Bad segment at 0x{start:04X}")
        blocks.append((start, data[pos : pos + size]))
        pos += size
    return blocks


def with_init(raw):
    blocks = segments(raw)
    if len(blocks) != 2 or blocks[0][0] != START or blocks[1] != (RUNAD, pack("<H", START)):
        raise ValueError("Expected the Oscar64 program at $2000 followed by RUNAD")
    if START + len(blocks[0][1]) > 0xBC00:
        raise ValueError("The program exceeds the XL/XE memory window")
    return HEADER + segment(INIT, BASIC_OFF) + segment(INITAD, pack("<H", INIT)) + raw


def release_image(data):
    if sha256(data).hexdigest() != PROGRAM_SHA256:
        raise ValueError("ROFK.XEX does not match Standard Edition 1.0")
    return segments(data)[2][1]


if __name__ == "__main__":
    PROGRAM.write_bytes(with_init((BUILD / "game.xex").read_bytes()))
