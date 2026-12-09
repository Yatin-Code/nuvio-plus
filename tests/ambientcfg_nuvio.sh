#!/bin/sh
# CHECKPOINT 31 — store oficial do Modo Ambiente (ambientcfg.c, so com a flag).
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp "${TMPDIR:-/tmp}/nuvio-ambientcfg.XXXXXX")
trap 'rm -f "$tmp"' EXIT
SDL_CFLAGS=$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "")
# shellcheck disable=SC2086
cc -std=c11 -Wall -Wextra -Isrc $SDL_CFLAGS tests/ambientcfg_nuvio.c -o "$tmp" $(pkg-config --libs sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_image -lSDL2_ttf") -lm
"$tmp"
cc -std=c11 -Isrc $SDL_CFLAGS -c src/ambientcfg.c -o "$tmp.o"
