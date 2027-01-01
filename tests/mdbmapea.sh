#!/bin/bash
# O servico de numeracao do MDBList (src/mdbmapea.c) contra o
# mdbListEpisodeMappingService.js, com fontes injetadas (meta do add-on e
# TMDB falsos, relogio sob controle). Sem rede, sem SDL.
#
#   bash tests/mdbmapea.sh   (SANITIZE=1 para a versao com filtros)
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdbmapea-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
cc -O1 -g -Wall -Wextra -Isrc ${san[@]+"${san[@]}"} \
  src/mdbmapea.c src/epmapa.c src/js.c tests/mdbmapea.c -o "$tmp/mdbmapea" \
  -lpthread -lm
"$tmp/mdbmapea"
