"""Small XL/XE fixture for exercising the compiled 6502 code."""

from py65.devices.mpu6502 import MPU
from xex import INITAD, PROGRAM, RUNAD, segments, symbols

PORTA, PORTB = 0xD300, 0xD301
TRIG0, CONSOL, KBCODE, SKSTAT = 0xD010, 0xD01F, 0xD209, 0xD20F
RTCLOK, VCOUNT = 0x14, 0xD40B
UP, LEFT, RIGHT, DOWN = range(4)
STICK = (1, 4, 8, 2)
KEYS = (0x0A, 0x00, 0x02, 0x22)
STEPS = (-22, -1, 1, 22)
SPACE = 0x21


class Game:
    def __init__(self, portb=0xFD):
        self.sym = symbols()
        self.ram = ram = bytearray(65536)
        self.cpu = cpu = MPU(memory=ram)
        cpu.sp = 0xF5
        ram[PORTB] = portb
        for address, data in segments(PROGRAM.read_bytes()):
            if address <= 0xA000 < address + len(data) and not ram[PORTB] & 2:
                raise ValueError("Maze RAM is hidden by BASIC")
            self.put(address, data)
            if address == INITAD:
                cpu.stPushWord(0xFFFF)
                cpu.pc = cpu.WordAt(INITAD)
                self.run_to(0, 100)
        cpu.pc = cpu.WordAt(RUNAD)
        self.controls()
        ram[VCOUNT] = 125
        self.at("dl_set")
        cpu.step()
        ram[RTCLOK] += 1  # The display-list switch waits for a new frame.

    def __getitem__(self, name):
        return self.ram[self.sym[name]]

    def __setitem__(self, name, value):
        self.ram[self.sym[name]] = value

    def put(self, address, data):
        self.ram[address : address + len(data)] = data

    def read(self, name, length, offset=0):
        start = self.sym[name] + offset
        return bytes(self.ram[start : start + length])

    def cell(self, row, column):
        return self.sym["shadow"] + row * 22 + column

    def position(self):
        return self.cpu.WordAt(self.sym["pp"])

    def controls(self, direction=None, key=None, fire=False, start=False):
        self.ram[PORTA] = 0xFF if direction is None else 0xFF ^ STICK[direction]
        self.ram[TRIG0] = 0 if fire else 1
        self.ram[CONSOL] = 6 if start else 7
        self.ram[SKSTAT] = 0xFF if key is None else 0xFB
        if key is not None:
            self.ram[KBCODE] = key

    def run_to(self, target, limit=500_000):
        # Present the next game deadline on each poll. The program advances
        # its clock and timers itself. The monitor test runs at PAL speed.
        cpu, ram = self.cpu, self.ram
        sample = self.sym["zc_sample"]
        for _ in range(limit):
            if cpu.pc == target:
                return
            if cpu.pc == sample:
                line = cpu.WordAt(self.sym["zc_nx_l"])
                frame = self["zc_nx_f"] + 256 * self["zc_nx_g"]
                count = (line + 1) // 2
                if count in (0, 156):
                    frame += count == 156
                    count = 1
                ram[RTCLOK] = frame & 255
                ram[RTCLOK - 1] = (frame >> 8) & 255
                ram[VCOUNT] = (124 + count) % 156
            cpu.step()
        raise AssertionError(f"Timed out at PC={cpu.pc:04X} waiting for {target:04X}")

    def at(self, label):
        self.run_to(self.sym[label])

    def resume(self, label):
        self.cpu.step()
        self.at(label)

    def start(self, level=1, fire=False):
        self.at("get_key")
        for _ in range(level - 1):
            self.controls(key=SPACE)
            self.resume("get_key")
            self.controls()
            self.at("input_poll")
            self.resume("ui_getin")
        self.controls(fire=fire, start=not fire)
        self.at("game_pass")
        self.controls()

    def tick(self, direction=None, key=None, hold_guards=False):
        if hold_guards:
            self.ram[self.sym["tm"] + 1] = 255
        self.controls(direction, key)
        self.resume("game_pass")
