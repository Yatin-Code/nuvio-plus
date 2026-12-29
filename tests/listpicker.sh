#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-listpicker.XXXXXX")
trap 'rm -rf "$dir"' EXIT
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror ${CFLAGS:-} -Isrc src/listpicker.c tests/listpicker.c -o "$dir/test"
"$dir/test"
