#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# O selo de STATUS do destaque (T267): a tabela do web, os quatro casos do
# selo (os dois juntos, um so, nenhum), as portas de visibilidade, o parse do
# "status" da raiz do TMDB e o rotulo em caixa alta. Ver o .c.
#
#   bash tests/herostatus.sh
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  sources+=("$source")
done
# Portavel (como detail_cast_ok.sh): pkg-config no Linux, Homebrew no macOS.
if [ "$(uname -s)" = Linux ]; then
  cc "${sources[@]}" tests/herostatus.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-herostatus \
    -O1 -g $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf) \
    $(pkg-config --libs sdl2 SDL2_image SDL2_ttf) -lz -lGLESv2 -pthread -lm -ldl \
    -Wno-deprecated-declarations -Wno-macro-redefined
else
  cc "${sources[@]}" tests/herostatus.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-herostatus \
    -O1 -g -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wno-deprecated-declarations -Wno-macro-redefined
fi
${TMPDIR:-/tmp}/nuvio-herostatus
