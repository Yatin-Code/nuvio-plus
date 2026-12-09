#!/bin/sh
# CHECKPOINT 30 — Watch Party (so com a flag): codigo/erros/decode/RPC/tela.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp "${TMPDIR:-/tmp}/nuvio-festa.XXXXXX")
trap 'rm -f "$tmp"' EXIT
SDL_CFLAGS=$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "")
SDL_LIBS=$(pkg-config --libs sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_image -lSDL2_ttf")
# shellcheck disable=SC2086
cc -std=gnu11 -Wall -Wextra -Isrc $SDL_CFLAGS tests/festa_nuvio.c src/js.c src/jsw.c -o "$tmp" $SDL_LIBS -lm -lpthread
"$tmp"
cc -std=gnu11 -Isrc $SDL_CFLAGS -c src/festa.c -o "$tmp.o"
