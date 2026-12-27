#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
out=$(mktemp "${TMPDIR:-/tmp}/nuvio-catalog43_t113.XXXXXX")
trap 'rm -f "$out"' EXIT
cc ${flags[@]+"${flags[@]}"} -std=c11 -D_DEFAULT_SOURCE -pthread -Isrc \
  src/homeestado.c tests/catalog43_stubs.c tests/catalog43_t113.c \
  -o "$out" -O1 -g -Wall
"$out"
