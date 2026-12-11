#!/bin/bash
# Search keyboard: pill->field gap at 80/100/130% and the ?!# page. ~40 s: the
# app objects build in parallel at -O0.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-busca-teclado.XXXXXX")
trap 'rm -rf "$work"' EXIT
export NUVIO_DADOS="$work"
if [ "$(uname -s)" = Linux ]; then
  SDL_CFLAGS=($(pkg-config --cflags sdl2 SDL2_image SDL2_ttf))
  SDL_LIBS=($(pkg-config --libs sdl2 SDL2_image SDL2_ttf))
else
  SDL_CFLAGS=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2)
  SDL_LIBS=(-L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
fi
FLAGS=(-O0 -g -Isrc "${SDL_CFLAGS[@]}" -DNV_TRAKT_CLIENT_ID='"chave-de-teste"'
  -Wno-deprecated-declarations -Wno-macro-redefined)
# bash -c, nao sh -c: "${@:3}" (fatia de argumentos) e bashismo; no linux o
# sh e dash e morria com "Bad substitution" em cada objeto.
ls src/*.c src/dts/*.c | grep -v -E '^src/(main|busca)\.c$' | xargs -P 8 -I{} bash -c \
  'o="$1/$(echo "$2" | tr / _).o"; cc "${@:3}" -c "$2" -o "$o"' _ "$work" {} "${FLAGS[@]}"
if [ "$(uname -s)" = Linux ]; then
  cc "${FLAGS[@]}" ${BUSCA_C:+-DBUSCA_C="\"$BUSCA_C\""} ${SO_GAP:+-DSO_GAP} tests/busca_teclado.c "$work"/*.o -o "$work/t" \
    "${SDL_LIBS[@]}" -lz -lGL
else
  cc "${FLAGS[@]}" ${BUSCA_C:+-DBUSCA_C="\"$BUSCA_C\""} ${SO_GAP:+-DSO_GAP} tests/busca_teclado.c "$work"/*.o -o "$work/t" \
    "${SDL_LIBS[@]}" -lz -framework OpenGL
fi
"$work/t"
