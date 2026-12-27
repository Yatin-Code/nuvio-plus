#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Paridade T147-T149 e T152-T153 dos testes do web (data/repository/trakt*).
# Offline: fixtures na mao, sem rede.   bash tests/trakt43.sh   (SANITIZE=1 p/ sanitizers)
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-trakt43.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-O1 -g -Wall -Wextra)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  if [ "$(uname -s)" = Darwin ]; then export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"; fi
fi
"${CC:-cc}" "${flags[@]}" -DNV_DUBLE_SESSAO \
  tests/trakt43.c src/trakt.c src/traktscrobble.c src/metaep.c src/metaprov.c \
  src/js.c src/jsw.c tests/stub_fichameta.c \
  -Isrc -o "$dir/teste" -lpthread
"$dir/teste"
