#!/bin/bash
# Offline Linux regression for the 1.8.2 playback-state parity slice
# (resume / completion / content-end / seek recovery pure rules).
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-player182.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -Isrc -O1 -g -ffunction-sections -fdata-sections
  -Wno-unused-function -Wno-deprecated-declarations -Wno-macro-redefined)
read -r -a sdk <<< "$(pkg-config --cflags sdl2)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2)"
if [ "$(uname -s)" = Darwin ]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
cc "${flags[@]}" "${sdk[@]}" -c src/player.c -o "$dir/player.o"
cc "${flags[@]}" "${sdk[@]}" -c src/intro.c -o "$dir/intro.o"
cc "${flags[@]}" "${sdk[@]}" tests/player182_state.c "$dir/player.o" "$dir/intro.o" \
  -o "$dir/test" "${sdlLibs[@]}" -lm -lpthread
"$dir/test"
