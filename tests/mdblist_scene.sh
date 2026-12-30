#!/bin/bash
# Cena Tracking (clone02): linha MDBList, dialogo de vinculo e overlay,
# com disco temporario e sem rede (tests/mdblist_scene.c).
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdblist-scene.XXXXXX")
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
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
cc "${base[@]}" tests/mdblist_scene.c -o "$work/teste" "${objects[@]}" -Wl,--wrap=rede_postar_st_retry -lm -lz "${glLibs[@]}" "${sdlLibs[@]}"
NUVIO_DADOS="$work/dados" "$work/teste"
