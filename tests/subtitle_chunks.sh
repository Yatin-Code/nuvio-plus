#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -std=c11 -Wall -Wextra -Isrc tests/subtitle_chunks.c src/legextras.c -o "$dir/test"
node --experimental-default-type=module tests/subtitle_chunks.mjs "${1:-../reference-js/core/player/openSubtitlesHash.js}" "$dir/test"
