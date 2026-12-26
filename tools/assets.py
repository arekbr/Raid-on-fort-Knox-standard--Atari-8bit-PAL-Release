"""Read the art, animation and maze data from the Standard Edition player ZIP."""

from math import log2
from zipfile import ZipFile

from xex import BUILD, PLAYER, START, release_image

# Load addresses in the 1.0 XEX. Only data is read from the program.
SCREENS = {"splash": 0x5000, "title": 0x5380, "frame": 0x557A}
TABLES = {
    "title_line": (0x46A7, 22),
    "guard_row": (0x46BD, 8),
    "guard_col": (0x46C5, 8),
    "guardinit": (0x46CD, 32),
    "animbase": (0x3BFC, 4),
    "special": (0x46F9, 4),
    "reverse": (0x51FA, 4),
    "panim": (0x5774, 66),
    "barparts": (0x57B6, 8),
    "text_bonus": (0x57BE, 10),
    "turn": (0x57C8, 8),
    "ganim": (0x5800, 66),
    "deathanim": (0x57D0, 16),
    "text_over": (0x57E0, 9),
}


def array(name, data):
    rows = (data[i : i + 16] for i in range(0, len(data), 16))
    values = "".join("    " + ", ".join(map(str, row)) + ",\n" for row in rows)
    return f"static const unsigned char {name}[{len(data)}] = {{\n{values}}};\n"


def pitch_table(clock, offset, scale):
    """Match the VIC divider with the closest POKEY pitch in cents."""
    values = []
    for register in range(128):
        divisor = 127 - register or 128
        period = clock * scale * divisor / 1_108_405
        low = max(0, int(period) - offset)
        values.append(min((low, low + 1), key=lambda n: abs(log2((n + offset) / period))))
    return values


def sound_tables():
    # The joined pair uses the same divider for the high voice and the noise sweep.
    pair = pitch_table(1_773_447, 7, 32)
    return (
        array("pokey_bass", pitch_table(15_556.6, 1, 128))
        + array("pokey_alt", pitch_table(15_556.6, 1, 64))
        + array("pokey_pair_lo", [n & 255 for n in pair])
        + array("pokey_pair_hi", [n >> 8 for n in pair])
    )


def extract():
    with ZipFile(PLAYER) as archive:
        image = release_image(archive.read("ROFK.XEX"))

    def read(address, size):
        return image[address - START : address - START + size]

    BUILD.mkdir(exist_ok=True)
    for name, address in SCREENS.items():
        (BUILD / f"{name}.bin").write_bytes(read(address, 22 * 23))
    (BUILD / "mazes.bin").write_bytes(read(0xA000, 4 * 45))
    # One page per row of the animated glyphs, indexed by screen code.
    (BUILD / "glyphs.bin").write_bytes(read(0x4800, 8 * 256))
    font = array("font_code_slot", read(0x4325, 128)) + array("font_fixed", read(0x43A5, 80 * 8))
    (BUILD / "font.h").write_text(font, encoding="ascii")
    tables = "".join(array(name, read(*block)) for name, block in TABLES.items())
    (BUILD / "tables.h").write_text(tables, encoding="ascii")
    (BUILD / "pitch.h").write_text(sound_tables(), encoding="ascii")


if __name__ == "__main__":
    extract()
