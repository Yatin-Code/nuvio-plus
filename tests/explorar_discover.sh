#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-explorar-discover.XXXXXX")"
trap 'rm -rf "$work"' EXIT
export NUVIO_DADOS="$work/data"
mkdir -p "$NUVIO_DADOS"
if [[ "$(uname -s)" == Linux ]]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGLESv2)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
sources=()
for source in src/*.c src/dts/*.c; do
  [[ "$source" == src/main.c ]] || sources+=("$source")
done
for mode in legacy parity; do
  parity=()
  [[ "$mode" == parity ]] && parity=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc -O1 -g -Isrc "${parity[@]}" "${sources[@]}" tests/explorar_discover.c \
    -o "$work/test-$mode" -lm -lz -pthread "${glFlags[@]}" "${sdlFlags[@]}" \
    -Wno-deprecated-declarations -Wno-macro-redefined
  "$work/test-$mode"
done
printf 'explorar_discover: legacy and parity Back/focus paths passed\n'
