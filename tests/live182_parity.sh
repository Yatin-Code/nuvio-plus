#!/bin/bash
# Nuvio Plus 1.8.2 Live TV parity regression runner (AG5, offline Linux/macOS).
# Compiles src/livecat.c, src/dados.c, src/js.c and includes src/livetvdiag.c,
# src/livestall.h, src/livetv_regras.h via tests/live182_parity.c.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-live182-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
gc_flags=(-ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then gc_flags+=(-Wl,-dead_strip); else gc_flags+=(-Wl,--gc-sections); fi
san_flags=()
if [ "${SANITIZE:-0}" = 1 ]; then san_flags=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc tests/live182_parity.c src/livecat.c src/dados.c src/js.c -Isrc \
  -DNV_REC_URL='"http://rec.test"' \
  -O1 -g -Wall -Wextra -Wno-unused-function -Wno-unused-parameter \
  "${san_flags[@]}" "${gc_flags[@]}" -lm -lpthread -o "$tmp/live182_parity"
NUVIO_DADOS="$tmp/data" "$tmp/live182_parity" | grep -v "^\[dados\]"
