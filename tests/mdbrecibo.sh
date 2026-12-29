#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdbrecibo.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -pthread \
  src/mdbrecibo.c src/idirmaos.c src/js.c tests/mdbrecibo.c -o "$dir/mdbrecibo-test" -lm
"$dir/mdbrecibo-test"
