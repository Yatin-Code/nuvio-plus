#!/bin/bash
# A missing readback leaves a library operation pending. Test both link orders:
# vistoep has a weak standalone fallback, but the real journal must always win.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-contapend-link.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
for mode in off on; do
  flags=()
  [ "$mode" = off ] || flags+=(-DNV_TPK_NUVIO_HOME)
  [ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  for order in journal-first fallback-first; do
    modules=(src/contapend.c tests/stub_account_identity.c src/vistoep.c)
    [ "$order" = journal-first ] || modules=(src/vistoep.c src/contapend.c tests/stub_account_identity.c)
    cc -O1 -g -Isrc "${flags[@]}" "${modules[@]}" src/js.c src/jsw.c tests/contapend.c -o "$tmp/test" -lpthread
    "$tmp/test" missing
  done
done
echo "contapend_link_order: PASS"
