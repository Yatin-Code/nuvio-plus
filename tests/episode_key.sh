#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
link=-Wl,--gc-sections
if [[ $(uname) = Darwin ]]; then link=-Wl,-dead_strip; fi
cc -O1 -ffunction-sections -fdata-sections -Isrc $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf) tests/episode_key.c "$link" -lm -o "$dir/test"
"$dir/test"
