#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -std=c11 -Wall -Wextra -Isrc tests/trailer_bars.c -o "$dir/test"
cp "${1:-../reference-js/core/media/trailerLetterbox.js}" "$dir/ref.mjs"
node tests/trailer_bars.mjs "$dir/ref.mjs" "$dir/test"
