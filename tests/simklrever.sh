#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# As regras de reverter do Simkl (T142/T243/S260): limiar com override dos
# creditos, portas do stop e da marcar, pergunta do semi-automatico com o
# intervalo de 48 h, resultado do /sync/history e a consulta do scrobble.
# So o modulo puro: sem rede, sem o resto do app.
#
#   bash tests/simklrever.sh
set -eu
cd "$(dirname "$0")/.."
cc src/simklrever.c src/js.c tests/simklrever.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-simklrever \
  -O1 -g -lm
${TMPDIR:-/tmp}/nuvio-simklrever
