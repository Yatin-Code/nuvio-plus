#!/bin/bash
# Ciclo de sync do MDBList no app, offline (tests/mdblistciclo.c): transporte
# falso, disco temporario do usuario, zero rede. ASan/UBSan com SANITIZE=1.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdblistciclo.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-Wall -Werror)
[ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
# dados.c ja tem avisos proprios de truncamento (fora deste escopo): compila
# sem -Werror; o ciclo e o motor de sync continuam estritos.
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -c src/dados.c -o "$dir/dados.o"
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc "${flags[@]}" \
  src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c \
  src/idirmaos.c src/js.c tests/mdblistciclo.c "$dir/dados.o" \
  -o "$dir/test" -lm -lpthread
NUVIO_DADOS="$dir/dados" "$dir/test"
