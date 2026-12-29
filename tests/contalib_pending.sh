#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-contalib-pending.XXXXXX")
trap 'rm -rf "$dir"' EXIT
for mode in off on; do
  flags=()
  [ "$mode" = off ] || flags+=(-DNV_TPK_NUVIO_HOME)
  [ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  for order in journal-first fallback-first; do
    modules=(src/contapend.c tests/stub_account_identity.c src/contalib.c src/vistoep.c)
    [ "$order" = journal-first ] || modules=(src/contalib.c src/vistoep.c src/contapend.c tests/stub_account_identity.c)
    cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -ffunction-sections -fdata-sections "${flags[@]}" "${modules[@]}" src/js.c src/jsw.c tests/contalib_pending.c -Wl,--gc-sections -o "$dir/test" -lpthread
    "$dir/test"
  done
done
echo "contalib_pending: PASS"
