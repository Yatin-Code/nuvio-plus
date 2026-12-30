#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-libstatus-auto.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-Wall -Wextra -Werror -Wno-format-truncation)
[ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc "${flags[@]}" src/salvos.c src/listpicker.c tests/libstatus_auto.c -o "$dir/test" -lm
"$dir/test"
