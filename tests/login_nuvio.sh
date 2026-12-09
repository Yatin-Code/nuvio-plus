#!/bin/bash
# 07.1 — host-only auth shell/focus checks, both flag modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-login-07.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/login.c|src/sessao.c|src/contaextra.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${base[@]}" "${opt[@]}" -c tests/login_nuvio.c -o "$work/test-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/sessao.c -o "$work/sessao-$modo.o"
  # contaextra.c (08/09) so existe com a flag: compila por modo, como sessao.
  cc "${base[@]}" "${opt[@]}" -c src/contaextra.c -o "$work/contaextra-$modo.o"
  cc "${objects[@]}" "$work/sessao-$modo.o" "$work/contaextra-$modo.o" "$work/test-$modo.o" -o "$work/test-$modo" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== login_nuvio flag=$modo"
  "$work/test-$modo"
done
