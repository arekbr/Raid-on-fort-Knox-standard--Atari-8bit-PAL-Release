# Raid on Fort Knox

**Standard Edition 1.0 for Atari XL/XE · PAL · 64 KB · One player**

[**Download the game**](release/raid-on-fort-knox-atari-1.0.zip?raw=1) · [Player guide](PLAY.txt) · [SHA-256](release/SHA256SUMS)

Empty the three vaults on the left and bring the gold back to the dollar
sign above the starting shaft. You can carry one bar at a time. The guards
speed up when you take a bar, and every unit left on the timer earns a
point when you get back.

![Title screen with the controls and starting level](docs/title.png) ![First maze after delivering a gold bar](docs/maze.png)

## Play

Unpack the ZIP and load **ROFK.XEX** on a PAL Atari XL/XE with at least
64 KB of RAM. Use a loader that runs INIT segments. The game switches off
BASIC before loading the maze data into RAM at `$A000`.

| Action | Joystick in port 1 | Atari keyboard |
| --- | --- | --- |
| Choose a starting level from 1 to 4 | | Space |
| Start | Fire | START |
| Read credits | | Hold C on the title screen |
| Move | Stick | P up, L left, semicolon right, period down |

Start on level 1. Head down the shaft, take the first left and approach
the gold from the left. Hold the next direction just before a junction.
Clear a maze for a bonus of 100 points per guard. Reach 1,000 points to
earn an extra life.

In Atari800, press F4 for START. To launch the game from a terminal, run

```sh
atari800 -xl -pal -nobasic -run ROFK.XEX
```

## Build

Use Git, GNU Make, Python 3.10 or later, CMake 3.15 or later and a C++17
compiler. Linux builds of Oscar64 also need the X11 development headers.
Run these commands from the repository root on macOS or Linux.

```sh
make toolchain
make
```

The first command builds [Oscar64 at 7841154](https://github.com/drmortalwombat/oscar64/tree/7841154a5b75bde6f9839e6e584ca3f7529019d7)
and fetches the [Atari XL/XE library at d77a774](https://github.com/arekbr/oscar64-atari-include/tree/d77a774063f4017b79e2c532607c129b775759e0)
into `.tools/`. You can also set `OSCAR64` to an existing compiler and
`ATARI_INCLUDE` to the directory containing `atari/gscreen.h`.

The build reads the character set, screens, animations and four mazes
from the verified copy of `ROFK.XEX` in the [player ZIP](release/raid-on-fort-knox-atari-1.0.zip).
It calculates the PAL POKEY pitch tables, compiles the game from
[src/main.c](src/main.c) and adds the BASIC switch to the new executable.
The result is `build/ROFK.XEX`. Use `make clean` to remove the build
products while keeping the toolchain.

## Tests and packaging

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install py65==1.2.0
make check
```

The tests run the compiled 6502 code. They cover loading, controls,
collisions, scoring, sound registers and restarting after game over.
A route test holds the guards still while the player collects all 21 bars
on each of the four maps. The release check compares the executable and
the contents of the player ZIP byte for byte.

`make smoke` boots all four starting levels with BASIC on and off in
Atari800. It uses monitor breakpoints to queue title events and checks
all 506 cells of the splash screen, title and maze against character RAM.
Set `ATARI800` to choose the emulator. The default uses AltirraOS.
To test XL OS revision 2 instead, set `ATARI_ROMS` to a directory with
your `ATARIXL.ROM` and `ATARIBAS.ROM` images. For offline use, choose
an emulator build with automatic ROM downloads disabled.

`make release` runs `make check` and writes the player ZIP and
`SHA256SUMS` to `build/`. The digest of the 1.0 download is in
[release/SHA256SUMS](release/SHA256SUMS).

## Credits

Original VIC-20 game developed by **John Moynihan**. Original game (C) Commodore 1982.

The *VIC-20 Contract Report – ROM Cartridge Software* dated May 5, 1982 lists Moynihan as the developer of cartridge VIC 1913 and gives *Bank Robber* as the earlier title.

[Oscar64](https://github.com/drmortalwombat/oscar64) by **drmortalwombat and contributors** compiles the game.
The port uses the [Oscar64 Atari XL/XE library](https://github.com/arekbr/oscar64-atari-include).
The player ZIP includes the [GNU General Public License, version 3](licenses/GPL-3.0.txt) supplied with both projects.

Hold **C** on the title screen to read the [credits](docs/credits.png). Release it to return to the same level selection.

## License

Our own code in this repository is available under the [MIT License](LICENSE). That covers the source, tools, tests and build files.

The license does not cover the Raid on Fort Knox name, graphics, sound or maze data, including the copies in the player ZIP and the screenshots. Rights in the original game belong to their owners. Original game (C) Commodore 1982. This is a free fan-made port, not affiliated with or endorsed by Commodore.

Oscar64 and the Atari XL/XE library keep their own license: [licenses/GPL-3.0.txt](licenses/GPL-3.0.txt).
