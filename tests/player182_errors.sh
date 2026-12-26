#!/bin/bash
# Offline error mapping, log redaction and stale seek retries.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-player182-errors.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cc -O1 -g -Wall -Wextra -Isrc src/fontesonda.c tests/player182_errors.c -o "$dir/t"
"$dir/t"
cc -DNV_TPK -std=gnu11 -O1 -g -Isrc -ffunction-sections -fdata-sections \
  $(pkg-config --cflags sdl2) tests/player182_stale.c -Wl,--gc-sections \
  $(pkg-config --libs sdl2) -lm -pthread -o "$dir/stale"
"$dir/stale"
