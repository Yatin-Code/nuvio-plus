#!/bin/bash
# O nucleo puro da traducao de numeracao de episodios (src/epmapa.c) contra os
# cenarios do web (episodeAirDateMapping.test.mjs). Sem rede, sem SDL.
#
#   bash tests/epmapa.sh   (SANITIZE=1 para a versao com filtros)
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-epmapa-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
cc -O1 -g -Wall -Wextra -Isrc ${san[@]+"${san[@]}"} \
  src/epmapa.c tests/epmapa.c -o "$tmp/epmapa" -lm
"$tmp/epmapa"
