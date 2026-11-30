#!/bin/bash
# Capture Home, its expanded sidebar, and Movie Details with the sample catalog.
#   bash tests/menu_nuvio_shot.sh <output-directory> [resource-directory]
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:?output directory is required}"
resources="${2:-$PWD/deploy/app}"
mkdir -p "$out"
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home-render.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
# Compare a stable moment before delayed poster expansion. Use matching fixtures
# without social rows or a live backend.
printf '%s\n' 'idioma 1' 'focusedPosterBackdropExpandEnabled 1' 'socialLocal 1' 'relogioTelaLocal 0' > "$work/data/ajustes.txt"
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
  "${cflags[@]}" -Wno-deprecated-declarations "${sources[@]}" tests/menu_nuvio_shot.c \
  -o "$work/shot" "${libs[@]}" -pthread -lm
"$work/shot" "$out" "$resources" "$work/data"
