#!/bin/bash
# Capture the Add-on order screen (step 15) with the fixture add-on list.
#   bash tests/ordemaddons_shot.sh <output-directory>
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:?output directory is required}"
mkdir -p "$out"
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ordemaddons-shot.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
if [ "$(uname -s)" = Linux ]; then
  read -r -a cflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf glesv2 egl zlib)"
  read -r -a libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf glesv2 egl zlib)"
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}" LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
else
  cflags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2)
  libs=(-L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
fi
sources=()
for src in src/*.c src/dts/*.c; do
  [ "$src" = src/main.c ] || sources+=("$src")
done
cc -DNV_LINUX_DESKTOP -DNV_TESTE_HOME -DNV_TPK_NUVIO_HOME -Isrc -O1 \
  "${cflags[@]}" -Wno-deprecated-declarations "${sources[@]}" tests/ordemaddons_shot.c \
  -o "$work/shot" "${libs[@]}" -pthread -lm 2>&1 | tail -5
NUVIO_DADOS="$work/data" "$work/shot" "$out" "$work/data"
