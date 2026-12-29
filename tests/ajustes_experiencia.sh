#!/bin/bash
# CHECKPOINT S018 — clone02/native profile switch, confirmation and rollback.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ajustes-experiencia.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
case "$(uname -s)" in
  Darwin) glLibs=(-framework OpenGL) ;;
  *) glLibs=(-lGL) ;;
esac
base=(-O1 -g -Isrc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
if [ "${SANITIZE:-0}" = 1 ]; then
  base+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
fi
objects=()
build_log="$work/build.log"
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  if ! cc "${base[@]}" -c "$source" -o "$object" >>"$build_log" 2>&1; then
    tail -n 100 "$build_log"
    exit 1
  fi
  objects+=("$object")
done
if ! cc "${base[@]}" tests/ajustes_experiencia.c -o "$work/test" \
  "${objects[@]}" -lm -lz "${glLibs[@]}" "${sdlLibs[@]}" >>"$build_log" 2>&1; then
  tail -n 100 "$build_log"
  exit 1
fi
"$work/test"
