#!/bin/bash
# Visao geral POR PERFIL (get_sync_overview) com a flag: parser puro + ciclo
# real de sync.c contra o fake de tests/syncordem.c. Ver o cabecalho do .c.
#   bash tests/syncvisao_perfis.sh
set -eu
cd "$(dirname "$0")/.."
bin="${TMPDIR:-/tmp}/nuvio-syncvisao-perfis-tests"
dir="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-syncvisao-perfis.XXXXXXXX")"
trap 'rm -rf "$dir"' EXIT
export NV_T_DIR="$dir"
cc -O1 -g -Isrc -Itests -pthread -DNV_TPK_NUVIO_HOME \
  -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -Wall -Wno-deprecated-declarations -Wno-macro-redefined -Wno-unused-function \
  src/sync.c tests/stub_contapend.c src/catordem.c src/catordemcache.c src/contacache.c src/js.c src/jsw.c \
  tests/syncvisao_perfis.c -o "$bin"
"$bin"
