#!/bin/bash
# Transporte HTTP do sync MDBList, com rede falsa (tests/mdblistrede.c).
# ASan/UBSan com SANITIZE=1.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdblistrede.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-O1 -g -Wall -Wextra -Wno-deprecated-declarations)
[ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
cc "${flags[@]}" tests/mdblistrede.c src/js.c -Isrc -o "$dir/test" -lpthread -lm
"$dir/test"
