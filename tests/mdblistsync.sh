#!/bin/bash
# Motor de sync do MDBList, offline (tests/mdblistsync.c): transporte falso,
# zero rede. ASan/UBSan com SANITIZE=1.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdblistsync.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-Wall -Werror)
[ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc "${flags[@]}" \
  src/mdblistsync.c src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c \
  tests/mdblistsync.c \
  -o "$dir/test" -lm
"$dir/test"
