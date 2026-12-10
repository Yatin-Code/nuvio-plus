#!/bin/bash
# CHECKPOINT 11.1 — host checks for the experience-mode selection shell
# (Essential/Advanced -> layout Modern/Grid/Classic), both modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-experiencia.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  # text.c e recompilado POR MODO: os estilos EXP_* moram sob a flag na
  # tabela do text.c, e o objeto flag-less nao os resolve no modo ligado.
  case "$source" in src/main.c|src/experiencia.c|src/text.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc "${base[@]}" "${opt[@]}" -c src/text.c -o "$work/text-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/experiencia_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/text-$modo.o" "$work/test-$modo.o" -o "$work/test-$modo" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== experiencia flag=$modo"
  "$work/test-$modo"
done
