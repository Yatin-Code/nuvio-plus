#!/bin/bash
# O nome do arquivo do proximo episodio (src/nextarq.c) contra a matriz do
# teste de referencia do web. Sem rede.
#   bash tests/nextarq.sh
set -eu
cd "$(dirname "$0")/.."
bin="${TMPDIR:-/tmp}/nuvio-nextarq-tests"
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc -O1 -g ${flags[@]+"${flags[@]}"} -Wall -Wextra -Werror tests/nextarq.c -o "$bin"
"$bin"
