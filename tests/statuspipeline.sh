#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-statuspipeline.XXXXXX")
trap 'rm -rf "$dir"' EXIT
for mode in off on; do
  flags=()
  [ "$mode" = off ] || flags+=(-DNV_TPK_NUVIO_HOME)
  [ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  for order in library-first journal-first; do
    modules=(src/contalib.c src/contapend.c tests/stub_account_identity.c)
    [ "$order" = library-first ] || modules=(src/contapend.c tests/stub_account_identity.c src/contalib.c)
    cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -ffunction-sections -fdata-sections -Isrc "${flags[@]}" src/salvos.c "${modules[@]}" src/vistoep.c src/js.c src/jsw.c tests/statuspipeline.c -Wl,--gc-sections -o "$dir/test" -lpthread -lm
    "$dir/test"
  done
done
