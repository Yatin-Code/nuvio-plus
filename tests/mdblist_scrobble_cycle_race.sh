#!/bin/bash
# Isolated early transport failure, offline real cycle and auth.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-failure.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -ffunction-sections -fdata-sections -Isrc)
link=(-Wl,--gc-sections -Wl,--wrap=pthread_create -Wl,--wrap=pthread_cond_wait -Wl,--wrap=fopen)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
  link+=(-no-pie)
fi
cc "${flags[@]}" tests/mdblist_scrobble_cycle_race.c src/mdblistciclo.c src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c "${link[@]}" -o "$dir/test" -lpthread -lm
"$dir/test" "$@"
