#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-idirmaos.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -pthread \
  src/idirmaos.c tests/idirmaos.c -o "$dir/idirmaos-test"
"$dir/idirmaos-test"
