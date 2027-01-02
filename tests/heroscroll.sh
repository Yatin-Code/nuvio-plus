#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# A rolagem da sinopse do destaque (T248/T249): o plano overflow-only e a
# maquina de fases (espera/rola/pausa/volta/ciclos, pausa e retomada). So o
# modulo puro: sem janela, sem rede, sem o resto do app.
#
#   bash tests/heroscroll.sh
set -eu
cd "$(dirname "$0")/.."
cc src/heroscroll.c tests/heroscroll.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-heroscroll \
  -O1 -g -lm
${TMPDIR:-/tmp}/nuvio-heroscroll
