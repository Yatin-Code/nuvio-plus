#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# "notas=0/11" (#205): extras_pedir com rede falsa — o Trakt sozinho publica a
# sua nota, e com chave do MDBList os POSTs por provedor publicam as demais.
# Sem libcurl, sem conta: NUVIO_TRAILER_TEST desvia a rede para o teste (o
# binario liga os *_teste do proprio teste pelo nome).
set -eu
cd "$(dirname "$0")/.."
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
cc -O1 -g -Wall -Wextra -DNUVIO_TRAILER_TEST -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  ${san[@]+"${san[@]}"} \
  src/extras.c src/notasfontes.c src/js.c tests/notas0.c \
  -lpthread -o ${TMPDIR:-/tmp}/nuvio-notas0-tests
${TMPDIR:-/tmp}/nuvio-notas0-tests
