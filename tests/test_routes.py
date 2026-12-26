"""Empty the vaults on every map using only turns at cell boundaries."""

import unittest
from collections import deque

from game import STEPS, Game


def next_turn(game):
    start = game.position()
    targets = (
        {game.cell(0, 19)}
        if game["carry"]
        else {
            game.cell(row, col)
            for row in (9, 11, 13)
            for col in (4, 5, 6)
            if game.ram[game.cell(row, col)] in (0x51, 0x57)
        }
    )
    queue = deque([(start, None)])
    seen = {start}
    while queue:
        cell, first = queue.popleft()
        for direction, offset in enumerate(STEPS):
            neighbor = cell + offset
            move = direction if first is None else first
            if neighbor in targets:
                return move
            if neighbor not in seen and game.ram[neighbor] == 0x20:
                seen.add(neighbor)
                queue.append((neighbor, move))
    raise AssertionError(f"No route from {start:04x} to {targets}")


class RouteTests(unittest.TestCase):
    def test_seven_bars_in_every_vault(self):
        for maze in range(4):
            with self.subTest(maze=maze):
                self.collect_all(maze)

    def collect_all(self, maze):
        game = Game()
        game.at("get_key")
        game.controls(fire=True)
        game.at("level_start")
        game["maze_index"] = maze
        game["nguards"] = 7
        game.put(game.sym["vault"], [7] * 3)
        game.at("game_pass")
        game.controls()
        game.ram[game.sym["tm"] + 1] = 255
        game.at("ui_idle")
        initial = game.read("gpos", 14)
        delivered = [0, 0, 0]
        for _ in range(30_000):
            # Keep the guards still. The game handles all movement, time,
            # gold, points and the transition to the next maze.
            game.ram[game.sym["tm"] + 1] = 255
            game.controls(None if game["pcount"] else next_turn(game))
            game.at("game_pass")
            carrying = game["carry"]
            before = int(game.read("score_line", 5))
            points = game["bar"]
            game.at("ui_idle")
            if carrying and not game["carry"]:
                delivered[carrying - 1] += 1
                bonus = 700 if sum(delivered) == 21 else 0
                self.assertEqual(int(game.read("score_line", 5)), before + points + bonus)
            if game["maze_index"] != maze:
                break
        self.assertEqual(delivered, [7, 7, 7])
        self.assertEqual(game.read("gpos", 14), initial)
        self.assertEqual(game["maze_index"], (maze + 1) % 4)
        self.assertEqual(game.read("vault", 3), bytes([7] * 3))
        self.assertEqual(game["nguards"], 7)
        self.assertEqual(game["lives"], 3)
        self.assertEqual(game["extra_latch"], 1)
        self.assertEqual(game["gs_err_code"] | game["gs_err_pool"], 0)
