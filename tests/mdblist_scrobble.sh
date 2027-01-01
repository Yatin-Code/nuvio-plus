#!/bin/bash
# Focused offline test for MDBList v2 scrobble (T135/T136/S256).
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-scrobble.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -DNV_VERSAO=\"1.8.2\" -O1 -g -Isrc -Itests -pthread -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
  link+=(-no-pie)
fi
cc "${flags[@]}" src/mdblistscrobble.c src/mdblistciclo.c src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c src/jsw.c src/mdbmapea.c src/epmapa.c tests/mdblist_scrobble.c "${link[@]}" -o "$dir/test" -lm
"$dir/test"
