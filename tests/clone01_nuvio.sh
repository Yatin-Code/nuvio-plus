#!/bin/bash
# CLONE-01 — host checks for the opt-in profile chooser copy, both modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-clone01.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc -DNV_PERFILSEL_TEST "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/perfilsel.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc "${base[@]}" "${opt[@]}" -c tests/clone01_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/test-$modo.o" -o "$work/test-$modo" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== clone01 flag=$modo"
  "$work/test-$modo"
done
