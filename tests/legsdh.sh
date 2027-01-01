#!/bin/bash
# O filtro SDH (src/legsdh.c) contra a semantica do subtitleSdhFilter.js do
# web. Sem rede e sem GL.
#   bash tests/legsdh.sh
set -eu
cd "$(dirname "$0")/.."
bin="${TMPDIR:-/tmp}/nuvio-legsdh-tests"
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc -O1 -g ${flags[@]+"${flags[@]}"} -Wall -Wextra -Werror tests/legsdh.c \
  -Isrc -o "$bin"
"$bin"
