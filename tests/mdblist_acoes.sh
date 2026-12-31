#!/bin/bash
# Focused offline test for MDBList tracking actions (T135/T136/D09/S055/S059).
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-acoes.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -O1 -g -Isrc -Itests -pthread -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
  link+=(-no-pie)
fi
cc "${flags[@]}" src/mdblistacoes.c src/mdblistciclo.c src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c src/jsw.c tests/mdblist_acoes.c "${link[@]}" -o "$dir/test" -lm
"$dir/test"
