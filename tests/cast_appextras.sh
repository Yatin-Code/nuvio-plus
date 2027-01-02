#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# # T224: o cast do app_extras na ficha, sem rede
# (descdebounce.h, # (SANITIZE=1 para ASan/UBSan)
set -eu
cd "$(dirname "$0")/.."
flags=(-O1 -g -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-macro-redefined -Wno-deprecated-declarations)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} -DNV_DESC_MIN_MS=0ull src/cwordem.c tests/cast_appextras.c src/cotacat.c src/js.c src/metaprov.c src/colecoes.c src/redeurl.c src/catordem.c -o ${TMPDIR:-/tmp}/nuvio-cast_appextras-tests
${TMPDIR:-/tmp}/nuvio-cast_appextras-tests
cc ${flags[@]+"${flags[@]}"} tests/colcusto.c src/js.c src/colecoes.c src/redeurl.c -o ${TMPDIR:-/tmp}/nuvio-colcusto
${TMPDIR:-/tmp}/nuvio-colcusto
