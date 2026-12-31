#!/bin/bash
# Offline threshold helper only, no account or transport.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-threshold.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -Wall -Wextra -Werror -ffunction-sections -fdata-sections)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
cc "${flags[@]}" src/mdbtrack.c tests/mdblist_threshold.c -Wl,--gc-sections -o "$dir/test" -lm
"$dir/test"
