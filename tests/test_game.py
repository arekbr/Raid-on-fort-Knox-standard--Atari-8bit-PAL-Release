"""Regression tests for the linked XL/XE game."""

import unittest
from zipfile import ZipFile

from game import DOWN, KEYS, PORTB, SPACE, STEPS, UP, Game
from package import package
from xex import PLAYER, PROGRAM, ROOT, segments, with_init


class ProgramTests(unittest.TestCase):
    def test_player_download(self):
        with ZipFile(PLAYER) as archive:
            self.assertEqual(archive.namelist(), ["ROFK.XEX", "PLAY.txt", "GPL-3.0.txt"])
            self.assertEqual(archive.read("ROFK.XEX"), PROGRAM.read_bytes())
            self.assertEqual(archive.read("PLAY.txt"), (ROOT / "PLAY.txt").read_bytes())
        self.assertEqual(
            package(PROGRAM.read_bytes(), (ROOT / "PLAY.txt").read_bytes()), PLAYER.read_bytes()
        )

    def test_bad_program(self):
        data = bytearray(PROGRAM.read_bytes())
        data[-8] ^= 1
        with self.assertRaises(ValueError):
            package(data, b"")
        for broken in (b"", data[:-1], b"\xff\xff\x00\x02\x00\x01"):
            with self.assertRaises(ValueError):
                segments(broken)
        with self.assertRaises(ValueError):
            with_init(data)

    def test_basic_switch(self):
        for portb in (0xFD, 0xFF, 0x81):
            game = Game(portb)
            self.assertEqual(game.ram[PORTB], portb | 2)
            self.assertEqual(game.ram[0x03F8], 1)
            self.assertEqual(game.read("md_maps", 180), (PROGRAM.parent / "mazes.bin").read_bytes())


class GameTests(unittest.TestCase):
    def test_splash_credits(self):
        game = Game()
        game.at("long_delay")
        # Screen codes 104 through 111 select the lowercase credit glyphs.
        alphabet = "aceknors"

        def letter(c):
            if c.islower():
                return 104 + alphabet.index(c)
            return ord(c) - 64 if c.isupper() else ord(c)

        for row, text in {
            13: "ORIGINAL VIC-20 GAME",
            14: "BY JOHN MOYNIHAN",
            15: "(C) COMMODORE 1982",
            20: "BUILT WITH Oscar64",
        }.items():
            codes = bytes(map(letter, text.center(22)))
            self.assertEqual(game.read("shadow", 22, row * 22), codes)
            for code in set(codes) - {32}:
                slot = game.read("font_code_slot", 1, code)[0]
                self.assertLess(slot, 80)
                self.assertTrue(any(game.read("gs_font", 8, 8 * slot)))

    def test_return_from_credits(self):
        for start in (False, True):
            game = Game()
            game.at("get_key")
            game.controls(key=SPACE)
            game.resume("get_key")
            game.controls()
            game.at("ui_idle")
            expected = game.read("shadow", 506)
            self.assertEqual(expected[21 * 22 + 20], ord("2"))
            game.controls(key=0x12)  # Hold C on the title screen.
            game.at("ui_splash")
            game.at("eng_poll")
            game.resume("eng_poll")
            self.assertEqual(game.read("shadow", 506), game.read("scr_splash", 506))
            game.controls(start=start)
            game.at("ui_splash")
            self.assertEqual(game.read("shadow", 506), expected)
            self.assertEqual(game["level"], 2)
            if start:
                game.at("game_pass")
                self.assertEqual(game["nguards"], 2)
            else:
                game.resume("ui_idle")
                self.assertEqual(game["input_ev"], 0)

    def test_cold_title(self):
        game = Game()
        game.at("get_key")
        self.assertEqual(game["rofk_gs_st"], 0)
        self.assertEqual(game.ram[0xD208], 0x51)
        self.assertEqual(game.cpu.WordAt(0x230), game.sym["scr_dl"])
        for column in (5, 13):
            self.assertEqual(game.read("shadow", 5, 3 * 22 + column), b"0000 ")
        prompt = " PRESS 'START' OR FIRE"
        codes = bytes(ord(c) - 64 if c.isupper() else ord(c) for c in prompt)
        self.assertEqual(game.read("shadow", 22, 19 * 22), codes)

    def test_high_score_includes_units(self):
        for last, best in ((12340, 12349), (12349, 12340), (12345, 12345), (9999, 10000)):
            with self.subTest(last=last, best=best):
                game = Game()
                game.at("front_end")
                scores = game.sym["score_line"]
                game.put(scores, f"{last:05}".encode())
                game.put(scores + 16, f"{best:05}".encode())
                game.at("get_key")
                self.assertEqual(game.read("shadow", 5, 3 * 22 + 5), f"{last:05}".encode())
                self.assertEqual(
                    game.read("shadow", 5, 3 * 22 + 13), f"{max(last, best):05}".encode()
                )

    def test_levels_and_wrap(self):
        maps = set()
        for presses in range(5):
            game = Game()
            game.start(presses + 1, fire=bool(presses % 2))
            level = 1 + presses % 4
            self.assertEqual(game["level"], level)
            self.assertEqual(game["nguards"], level)
            self.assertEqual(game["barperiod"], 9 - level)
            self.assertEqual(game.read("vault", 3), bytes([level] * 3))
            self.assertEqual(game.read("maze_slot", 45), game.read("md_maps", 45, 45 * (level % 4)))
            maps.add(game.read("maze_slot", 45))
        self.assertEqual(len(maps), 4)

    def test_early_start_and_fire(self):
        for button in ("start", "fire"):
            game = Game()
            game.at("ui_title")
            game.controls(**{button: True})
            game.at("zc_tick")
            game.controls()
            game.at("game_pass")
            self.assertEqual(game["level"], 1)

    def test_space_then_start(self):
        game = Game()
        game.at("ui_title")
        game.controls(key=SPACE)
        for _ in range(7):
            game.resume("zc_tick")
        game.controls(start=True)
        game.at("game_pass")
        self.assertEqual(game["level"], 2)

    def test_controls_at_junction(self):
        for direction, step in enumerate(STEPS):
            for keyboard in (True, False):
                with self.subTest(direction=direction, keyboard=keyboard):
                    game = Game()
                    game.start()
                    game.at("ui_idle")
                    # A dropped input must fail even when testing the initial direction.
                    game["pdir"] = 3 - direction
                    center = game.cell(11, 2)
                    game.put(game.sym["pp"], center.to_bytes(2, "little"))
                    if keyboard:
                        game.controls(key=KEYS[direction] | 0x40)
                    else:
                        game.controls(direction)
                    game.at("game_pass")
                    game.at("ui_idle")
                    self.assertEqual(game.position(), center + step)
                    self.assertEqual(game["pdir"], direction)
                    game.controls()
                    game.at("game_pass")
                    self.assertEqual(game["keycode"], 64)

    def test_timer_and_sound(self):
        game = Game()
        game.start()
        game["bar"] = 1
        game["carry"] = 1
        game["gspeed"] = 2
        game.tick(DOWN)
        self.assertEqual(game["bar"], 0)
        self.assertEqual(game["gspeed"], 1)
        self.assertEqual(game.ram[0xD207], 0xA4)
        game.tick(DOWN)
        self.assertEqual(game.ram[0xD204], 227)
        self.assertEqual(game.ram[0xD205] & 0xF0, 0xA0)

    def test_extra_life_only_once(self):
        game = Game()
        game.start(3)
        for points, expected in ((999, 1000), (1999, 2000), (99999, 0)):
            game.put(game.sym["score_line"], f"{points:05}".encode())
            game["bar"] = game["carry"] = 1
            game["vault_index"] = game["pcount"] = game["tm"] = 0
            game["pdir"] = UP
            game.tick(hold_guards=True)
            self.assertEqual(game.read("score_line", 5), f"{expected:05}".encode())
            self.assertEqual(game["lives"], 3)
            self.assertEqual(game["carry"], 0)
        self.assertEqual(game["et_late"], 3)

    def test_collision_and_restart(self):
        game = Game()
        game.start(3)
        game.put(game.sym["vault"], [2, 1, 3])
        game.put(game.sym["score_line"], b"01239")
        game["carry"] = 1
        for lives in (1, 0, -1):
            game.put(game.sym["pp"], game.cell(5, 19).to_bytes(2, "little"))
            game["pcount"] = game["tm"] = 0
            game["pdir"] = UP
            game.ram[game.cell(4, 19)] = 0xC0
            if lives < 0:
                game.resume("front_end")
                break
            game.resume("game_pass")
            self.assertEqual(game["lives"], lives)
            self.assertEqual(game["carry"], 0)
            self.assertEqual(game.read("vault", 3), bytes([2, 1, 3]))
            self.assertEqual(game.position(), game.cell(1, 19))
        game.start(fire=True)
        self.assertEqual(game["lives"], 2)
        self.assertEqual(game.read("vault", 3), bytes([3] * 3))
        self.assertEqual(game.read("score_line", 5), b"00000")
        self.assertEqual(game.read("score_line", 5, 16), b"01239")
