#!/bin/sh
# CHECKPOINT 29 — rota oficial `plugins` (pluginsrota.c): foco/acoes/status.
# So existe com NV_TPK_NUVIO_HOME (o teste define a flag ao incluir o .c);
# sem a flag o modulo nem preprocessa (mesma regra do colecoesui).
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp "${TMPDIR:-/tmp}/nuvio-pluginsrota.XXXXXX")
trap 'rm -f "$tmp"' EXIT
if command -v pkg-config >/dev/null 2>&1; then
  SDL_CFLAGS=$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)
else
  SDL_CFLAGS=""
fi
# shellcheck disable=SC2086
cc -std=c11 -Wall -Wextra -Isrc $SDL_CFLAGS tests/pluginsrota_nuvio.c -o "$tmp" $(pkg-config --libs sdl2 SDL2_image SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_image -lSDL2_ttf") -lm
"$tmp"
# Sem a flag, pluginsrota.c nao pode vazar simbolo nem quebrar a hospedeira:
cc -std=c11 -Isrc $SDL_CFLAGS -c src/pluginsrota.c -o "$tmp.o"
