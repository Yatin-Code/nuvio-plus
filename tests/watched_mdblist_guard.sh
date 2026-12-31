#!/bin/bash
# T077: offline watched-items MDBList guard through real sync.c, contapend.c, and mdbtrack.c.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-t077.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -O1 -g -Isrc -Itests -pthread -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
  link+=(-no-pie)
fi
cc "${flags[@]}" src/sync.c tests/stub_contapend.c src/catordem.c src/catordemcache.c src/contacache.c src/mdbtrack.c src/idirmaos.c src/mdbrecibo.c src/js.c src/jsw.c tests/watched_mdblist_guard_sync.c "${link[@]}" -o "$dir/sync" -lm
mkdir "$dir/data"
NV_T_DIR="$dir/data" "$dir/sync"
cc "${flags[@]}" src/contapend.c tests/stub_account_identity.c src/vistoep.c src/mdbtrack.c src/idirmaos.c src/mdbrecibo.c src/js.c src/jsw.c tests/watched_mdblist_guard_push.c "${link[@]}" -o "$dir/push" -lm
"$dir/push"
