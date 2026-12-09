#!/bin/sh
# CHECKPOINTS 08/09 — servidor personalizado + codigo de sincronia (so com a flag).
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp "${TMPDIR:-/tmp}/nuvio-contaextra.XXXXXX")
trap 'rm -f "$tmp"' EXIT
SDL_CFLAGS=$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "")
SDL_LIBS=$(pkg-config --libs sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_image -lSDL2_ttf")
# shellcheck disable=SC2086
cc -std=gnu11 -Wall -Wextra -Isrc $SDL_CFLAGS tests/contaextra_nuvio.c src/js.c -o "$tmp" $SDL_LIBS -lm -lpthread
"$tmp"
cc -std=c11 -Isrc $SDL_CFLAGS -c src/contaextra.c -o "$tmp.o"
