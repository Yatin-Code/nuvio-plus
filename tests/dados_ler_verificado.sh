#!/bin/bash
# Named offline fixture, isolated temporary directory.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-dados-read.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -ffunction-sections -fdata-sections)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
cc "${flags[@]}" tests/dados_ler_verificado.c src/dados.c -Wl,--gc-sections -Wl,--wrap=malloc -o "$dir/test" -lpthread
mkdir "$dir/data"
"$dir/test" "$dir/data"
