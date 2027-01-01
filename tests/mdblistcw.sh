#!/bin/bash
# O nucleo do leitor de Continuar da fonte MDBList, offline (tests/mdblistcw.c):
# retrato de mentira, zero rede. ASan/UBSan com SANITIZE=1.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdblistcw.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-Wall -Wextra -Werror)
[ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc "${flags[@]}" \
  src/mdbtrack.c src/mdbrecibo.c src/idirmaos.c src/js.c tests/mdblistcw.c \
  -o "$dir/test" -lm
"$dir/test"
