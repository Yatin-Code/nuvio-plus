#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-legauto.XXXXXX")
trap 'rm -rf "$work"' EXIT
cc tests/legauto.c -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -std=gnu11 -g -Wall -Wno-unused-function -Wno-macro-redefined -o "$work/t"
"$work/t"
flags=(-ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
cc tests/legauto_fonte_guardada.c src/linguas.c -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -std=gnu11 -g "${flags[@]}" \
  -Wall -Wextra -Wno-unused-function -Wno-macro-redefined -o "$work/fonte"
"$work/fonte"
