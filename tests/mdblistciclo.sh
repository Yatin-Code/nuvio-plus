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
  src/idirmaos.c src/js.c src/mdblistcw.c tests/mdblistciclo.c "$dir/dados.o" \
  -o "$dir/test" -Wl,--wrap=mdbtrack_registrar_irmaos -Wl,--wrap=realloc -lm -lpthread
if [ "${NV_TEST_CACHE_ALLOC:-0}" = 1 ] || [ "${NV_TEST_CACHE_BAD:-0}" = 1 ] || [ "${NV_TEST_BAD_REFRESH:-0}" = 1 ] || [ "${NV_TEST_RATINGS_GATE:-0}" = 1 ] || [ "${NV_TEST_RATINGS_RACE:-0}" = 1 ] || [ "${NV_TEST_PROFILE_RATINGS_RACE:-0}" = 1 ]; then
  NUVIO_DADOS="$dir/dados" "$dir/test"
else
  NUVIO_DADOS="$dir/dados" "$dir/test"
  NV_TEST_CACHE_ALLOC=1 NUVIO_DADOS="$dir/dados" "$dir/test"
  NV_TEST_CACHE_BAD=1 NUVIO_DADOS="$dir/dados" "$dir/test"
  NV_TEST_BAD_REFRESH=1 NUVIO_DADOS="$dir/dados" "$dir/test"
  NV_TEST_RATINGS_GATE=1 NUVIO_DADOS="$dir/dados" "$dir/test"
  NV_TEST_RATINGS_RACE=1 NUVIO_DADOS="$dir/dados" "$dir/test"
fi
