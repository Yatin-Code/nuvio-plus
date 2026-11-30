#!/bin/bash
# 05.1 — host checks for the opt-in 1.4.9 player overlay helpers, both modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-player-05.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
# Only the test object carries the flag: other units (notably home.c) reject
# it outside a TPK build. The test includes player.c, so it sees the flag'd
# constants directly.
base=(-O1 -g -Isrc -DNV_SHOT_HOOKS "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/player.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${base[@]}" "${opt[@]}" -c tests/player_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/test-$modo.o" -o "$work/test-$modo" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== player_nuvio flag=$modo"
  "$work/test-$modo"
done
