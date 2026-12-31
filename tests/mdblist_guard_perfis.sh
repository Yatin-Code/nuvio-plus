#!/bin/bash
# Offline focused auth guard + actual profile-session lock; no network/disk.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-guard.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -ffunction-sections -fdata-sections -Isrc)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
cc "${flags[@]}" -c src/perfis.c -o "$dir/perfis.o"
cc "${flags[@]}" tests/mdblist_guard_perfis.c "$dir/perfis.o" src/idirmaos.c -Wl,--gc-sections -Wl,--wrap=perfis_sessao_destravar -o "$dir/test" -lpthread -lm
"$dir/test"
