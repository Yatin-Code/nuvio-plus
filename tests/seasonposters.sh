#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# O poster de cada temporada (S073): guarda/le por (serie, temporada), a
# renovacao, o LRU e o esquecer. So o modulo puro: sem rede, sem o app.
#
#   bash tests/seasonposters.sh
set -eu
cd "$(dirname "$0")/.."
cc src/seasonposters.c tests/seasonposters.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-seasonposters \
  -O1 -g
${TMPDIR:-/tmp}/nuvio-seasonposters
