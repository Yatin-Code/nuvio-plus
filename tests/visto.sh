#!/bin/bash
# "Marcar como assistido" em Trakt, Simkl e conta Nuvio (visto.c) e a
# temporada inteira num pedido so (issue #108). Rede falsa em tests/visto.c;
# os modulos de verdade, sem SDL linkado, sem rede.
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-visto-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
cc -O1 -g -Wall -Wextra -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -Wno-deprecated-declarations -Wno-macro-redefined ${san[@]+"${san[@]}"} \
  -Dpthread_create=visto_test_create -Dpthread_detach=visto_test_detach \
  src/visto.c src/contapend.c tests/stub_account_identity.c src/simkl.c src/simklrever.c src/idirmaos.c src/syncprog.c src/progresso.c src/trakt.c tests/stub_fichameta.c src/traktscrobble.c src/metaep.c src/cwordem.c \
  src/vistoep.c src/js.c src/metaprov.c src/jsw.c src/mdblistacoes.c src/mdbrecibo.c src/mdbmapea.c src/epmapa.c tests/visto.c -o "$tmp/visto" -lpthread
"$tmp/visto"
