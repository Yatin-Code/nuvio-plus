#!/bin/bash
# Offline real session + profile + MDBList auth guard lock-order test.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-sessao.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -ffunction-sections -fdata-sections -Isrc)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
cc "${flags[@]}" tests/mdblist_guard_sessao.c src/mdblistauth.c src/perfis.c src/idirmaos.c -Wl,--gc-sections -Wl,--wrap=sessao_identidade_local_copiar -o "$dir/test" -lpthread -lm
timeout 10s "$dir/test"
