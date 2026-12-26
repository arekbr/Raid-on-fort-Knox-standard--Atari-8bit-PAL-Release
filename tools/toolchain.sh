#!/bin/sh
# Install a project-local compiler and Atari headers. Nothing is installed system-wide.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .tools

checkout() {
    dest=".tools/$1"
    if [ ! -e "$dest" ]; then
        git init -q "$dest"
        git -C "$dest" fetch --quiet --depth=1 "https://github.com/$2.git" "$3"
        git -C "$dest" checkout --quiet --detach FETCH_HEAD
    fi
    if [ ! -d "$dest/.git" ] || [ "$(git -C "$dest" rev-parse --verify HEAD)" != "$3" ] ||
       [ -n "$(git -C "$dest" status --porcelain --untracked-files=no)" ]; then
        echo "Expected a clean checkout of $2 at $3 in $dest." >&2
        echo "Move $dest aside and run make toolchain again." >&2
        exit 1
    fi
}

checkout oscar64 drmortalwombat/oscar64 7841154a5b75bde6f9839e6e584ca3f7529019d7
checkout atari arekbr/oscar64-atari-include d77a774063f4017b79e2c532607c129b775759e0

cmake -S .tools/oscar64 -B .tools/build -DCMAKE_BUILD_TYPE=Release
cmake --build .tools/build --config Release --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
cmake --install .tools/build --config Release --prefix "$PWD/.tools/local"
