#!/bin/bash
# Vinculo MDBList por perfil: fluxo de dispositivo, tokens, renovacao e
# isolamento, com rede e disco falsos (tests/mdblistauth.c).
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} tests/mdblistauth.c src/js.c -Isrc -o ${TMPDIR:-/tmp}/nuvio-mdblistauth-test \
  -O1 -g -Wall -Wextra -Wno-deprecated-declarations -Wl,--wrap=fopen -lpthread -lm
${TMPDIR:-/tmp}/nuvio-mdblistauth-test "$@"
