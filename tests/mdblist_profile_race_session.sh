#!/bin/bash
# Actual profile, account session, auth and cycle; fake memory disk and transport.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-profile-session.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -ffunction-sections -fdata-sections -Isrc)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
cc "${flags[@]}" tests/mdblist_profile_race_session.c tests/mdblist_profile_session_double.c src/perfis.c src/mdblistciclo.c src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c -Wl,--gc-sections -Wl,--wrap=pthread_create -Wl,--wrap=fopen -o "$dir/test" -lpthread -lm
"$dir/test"
