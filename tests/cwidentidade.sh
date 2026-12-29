#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# T154/T155/T156: identidade na montagem do "Continuar assistindo".
#
#   bash tests/cwidentidade.sh
#   SANITIZE=1 ASAN_OPTIONS=detect_leaks=0 bash tests/cwidentidade.sh
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-cwidentidade.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-O1 -g -Wall -Wno-deprecated-declarations -Wno-macro-redefined -Wno-unused-function)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
if [ "$(uname -s)" = Linux ]; then
  sdlInc=$(pkg-config --cflags sdl2 2>/dev/null || true)
else
  sdlInc="-I/opt/homebrew/include -I/opt/homebrew/include/SDL2"
fi
cc "${flags[@]+"${flags[@]}"}" src/catalogo.c src/progresso.c src/cwordem.c src/cwretido.c \
  tests/cwidentidade.c src/cotacat.c src/js.c src/metaprov.c src/colecoes.c \
  src/redeurl.c src/catordem.c -Isrc ${sdlInc} -o "$dir/teste" -lpthread
"$dir/teste"
