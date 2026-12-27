#!/bin/bash
# Exercise the real input guard without a player, display or wall clock.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
sed -n '/^void app_evento(const SDL_Event \*e) {/,/^  \/\/ Measurement anchors:/p' src/app.c >"$work/guard.inc"
grep -q 'Measurement anchors:' "$work/guard.inc"
echo '  if (e->type == SDL_KEYDOWN) delivered++; }' >>"$work/guard.inc"
for mode in off on; do
  flags=()
  if [ "$mode" = on ]; then flags+=(-DNV_TPK_NUVIO_HOME); fi
  cc -std=gnu11 -O1 -g -Isrc -I"$work" -I/opt/homebrew/include -I/usr/include/SDL2 \
    "${flags[@]}" "$@" tests/back_focus.c -o "$work/t"
  "$work/t"
done
