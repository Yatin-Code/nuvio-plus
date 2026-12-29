#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-contapend-identity.XXXXXX")
trap 'rm -rf "$dir"' EXIT
for mode in off on; do
  flags=()
  [ "$mode" = off ] || flags+=(-DNV_TPK_NUVIO_HOME)
  [ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  cc -O1 -g -Isrc "${flags[@]}" src/contapend.c tests/stub_account_identity.c src/vistoep.c src/js.c src/jsw.c tests/contapend_identity.c -o "$dir/test" -lpthread
  "$dir/test"
done
echo "contapend_identity: PASS"
