#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ldflag=-Wl,--gc-sections
if [ "$(uname)" = Darwin ]; then ldflag=-Wl,-dead_strip; fi
cc -O1 -g -ffunction-sections -fdata-sections "$ldflag" "$@" \
  src/catalogo.c src/progresso.c src/cwordem.c src/cwretido.c tests/cw_days.c \
  src/cotacat.c src/js.c src/metaprov.c src/colecoes.c src/redeurl.c src/catordem.c \
  -Isrc -I/usr/include/SDL2 -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -lpthread -lm -o "$work/test"
"$work/test"
