OSCAR64 ?= .tools/local/bin/oscar64
ATARI_INCLUDE ?= .tools/atari/include
PYTHON ?= python3
ATARI800 ?= atari800

# The screen library redraws the player and only the active guards on each pass.
FLAGS := -tm=atari -O2 -g -dGS_CODES=shadow -dGS_W=22 -dGS_H=23 \
         -dGS_REF0=pp -dGS_REF1=gpos -dGS_REF2=gdir -dGS_REF3=pdir -dGS_REF4=nguards

.PHONY: all toolchain check smoke release clean
all:
	@command -v "$(OSCAR64)" >/dev/null && test -f "$(ATARI_INCLUDE)/atari/gscreen.h" || \
		{ echo "Run 'make toolchain' or set OSCAR64 and ATARI_INCLUDE." >&2; exit 1; }
	"$(PYTHON)" -B tools/assets.py
	"$(OSCAR64)" $(FLAGS) -i="$(ATARI_INCLUDE)" -o=build/game.xex src/main.c
	"$(PYTHON)" -B tools/xex.py

toolchain:
	sh tools/toolchain.sh

check: all
	PYTHONPATH=tools "$(PYTHON)" -B -m unittest discover -s tests -v

smoke: all
	PYTHONPATH=tools "$(PYTHON)" -B tests/smoke.py "$(ATARI800)"

release: check
	"$(PYTHON)" -B tools/package.py

clean:
	rm -rf build
