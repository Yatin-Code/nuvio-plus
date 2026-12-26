#!/bin/sh
# Offline AG3 subtitle parity & regression test (Linux gcc / macOS cc compatible).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BIN=$(mktemp /tmp/sub182_parity.XXXXXX)
trap 'rm -f "$BIN"' EXIT
FLAGS=""
case "${SANITIZE:-}" in
  1) FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" ;;
  thread) FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g" ;;
esac
${CC:-cc} -std=c99 -D_POSIX_C_SOURCE=200809L -D_DARWIN_C_SOURCE -O1 -Wall -Wextra \
  $FLAGS -I"$ROOT/src" \
  "$ROOT/tests/sub182_parity.c" \
  "$ROOT/src/legauto.c" \
  "$ROOT/src/legenda.c" \
  "$ROOT/src/legenda2.c" \
  "$ROOT/src/legextras.c" \
  "$ROOT/src/legmemoria.c" \
  "$ROOT/src/legref.c" \
  "$ROOT/src/legsync.c" \
  "$ROOT/src/autosync.c" \
  "$ROOT/src/linguas.c" \
  -pthread -lm -o "$BIN"
"$BIN"
