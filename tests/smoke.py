"""Boot the XL/XE game in Atari800 and compare the display with the playfield."""

import os
import shutil
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from xex import BUILD, PROGRAM, symbols


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify_screen(ram, sym):
    """Check all 506 cells using the actual character numbers and glyph RAM."""
    require(len(ram) == 0xC000, "Incomplete Atari800 memory capture")
    require(ram[sym["rofk_gs_st"]] == 0, "Display initialization failed")
    for flag in ("gs_err_code", "gs_err_pool"):
        require(ram[sym[flag]] == 0, f"Renderer reported {flag}")
    require(ram[0x2F4] << 8 == sym["gs_font"], "Wrong character set")
    require(int.from_bytes(ram[0x230:0x232], "little") == sym["scr_dl"], "Wrong display list")
    for index in range(22 * 23):
        row, col = divmod(index, 22)
        code = ram[sym["shadow"] + index]
        if code < 128:
            slot = ram[sym["font_code_slot"] + code]
            src = sym["font_fixed"] + 8 * slot
            expected = ram[src : src + 8]
        else:
            expected = bytes(ram[sym["gs_glyphs"] + 256 * y + code] for y in range(8))
        actual = ram[sym["gs_mem"] + row * 40 + 9 + col]
        addr = sym["gs_font"] + 8 * actual
        require(ram[addr : addr + 8] == expected, f"Wrong glyph at row {row}, column {col}")


def boot(emulator, roms, basic, level, work):
    sym = symbols()
    args = [
        emulator,
        "-config",
        "test.cfg",
        "-no-autosave-config",
        "-xl",
        "-pal",
        "-basic" if basic else "-nobasic",
        "-nosound",
        "-turbo",
        *roms,
        "-bpc",
        f"{sym['long_delay']:04X}",
        "-run",
        str(PROGRAM),
    ]

    def stop(label):
        return [f"BPC {sym[label]:04X}", "CONT"]

    def event(value):
        return f"C {sym['input_ev']:04X} {value:02X}"

    # Queue the same Space and START events as the input routine. On level 1,
    # cycle all the way around so that the wrap from 4 to 1 is exercised.
    commands = ["WRITE 0000 BFFF splash.bin", *stop("get_key"), "WRITE 0000 BFFF title.bin"]
    choices = (level - 1) or 4
    for i in range(choices):
        commands += [event(0x20), *stop("level_apply"), *stop("get_key")]
        # Wait until the renderer has copied the new digit to character RAM.
        commands += [*stop("ui_idle"), *stop("ui_getin"), f"WRITE 0000 BFFF choice{i}.bin"]
    commands += [event(0x85), *stop("game_pass"), "WRITE 0000 BFFF maze.bin", "QUIT"]
    env = dict(os.environ, HOME=str(work), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    subprocess.run(
        args,
        input=("\n".join(commands) + "\n").encode("ascii"),
        env=env,
        cwd=work,
        timeout=20,
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.STDOUT,
    )

    def capture(name):
        ram = (work / f"{name}.bin").read_bytes()
        verify_screen(ram, sym)
        return ram

    capture("splash")
    capture("title")
    for i in range(choices):
        choice = capture(f"choice{i}")
        selected = 1 + (i + 1) % 4
        require(choice[sym["level"]] == selected, "Bad level selection")
        require(choice[sym["digit"]] == 48 + selected, "Bad level digit")
        require(choice[sym["shadow"] + 21 * 22 + 20] == 48 + selected, "Wrong level on screen")

    ram = capture("maze")
    maps = (BUILD / "mazes.bin").read_bytes()
    require(ram[0x3F8] == 1, "BASICF was not set")
    require(ram[0xA000 : 0xA000 + len(maps)] == maps, "Maze data hidden or missing")
    offset = 45 * (level % 4)
    slot = sym["maze_slot"]
    require(ram[slot : slot + 45] == maps[offset : offset + 45], "Wrong maze")
    require(ram[sym["nguards"]] == level, "Wrong guard count")
    vault = sym["vault"]
    require(ram[vault : vault + 3] == bytes([level] * 3), "Wrong vault contents")


def main():
    emulator = shutil.which(sys.argv[1])
    if not emulator:
        sys.exit("Set ATARI800 to a build with monitor breakpoints enabled.")
    roms = ["-xl-rev", "altirra", "-basic-rev", "altirra"]
    if os.environ.get("ATARI_ROMS"):
        folder = Path(os.environ["ATARI_ROMS"]).resolve()
        os_rom, basic_rom = folder / "ATARIXL.ROM", folder / "ATARIBAS.ROM"
        require(os_rom.is_file() and basic_rom.is_file(), "Missing XL or BASIC ROM")
        roms = [
            "-xlxe_rom",
            str(os_rom),
            "-xl-rev",
            "2",
            "-basic_rom",
            str(basic_rom),
            "-basic-rev",
            "c",
        ]
    for basic in (True, False):
        for level in range(1, 5):
            with TemporaryDirectory() as work:
                boot(str(Path(emulator).resolve()), roms, basic, level, Path(work))
            print(f"PASS  PAL  BASIC {'on ' if basic else 'off'}  level {level}")


if __name__ == "__main__":
    main()
