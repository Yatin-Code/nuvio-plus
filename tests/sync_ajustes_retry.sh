#!/bin/bash
# One named, offline sync retry scenario. Isolated temporary data.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-sync-retry.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -O1 -g -Isrc -Itests -pthread -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie); link+=(-no-pie); fi
cc "${flags[@]}" src/sync.c tests/stub_contapend.c src/catordem.c src/catordemcache.c src/contacache.c src/js.c src/jsw.c tests/sync_ajustes_retry.c "${link[@]}" -o "$dir/test"
mkdir "$dir/data"
NV_T_DIR="$dir/data" "$dir/test" "$@"
