#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-cwinicio.XXXXXX")
trap 'rm -rf "$dir"' EXIT
export NUVIO_DADOS="$dir/dados"
mkdir -p "$NUVIO_DADOS"
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/player.c) continue;; esac
  sources+=("$source")
done
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL -lm)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
cc "${sources[@]}" tests/cwinicio.c -Isrc -o "$dir/test" \
  -O1 -g "${sdlFlags[@]}" -lz "${glFlags[@]}" \
  -Wno-deprecated-declarations -Wno-macro-redefined
"$dir/test"
