#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "$TMPDIR/nuvio-vertudo-pag.XXXXXX")
trap 'rm -rf "$work"' EXIT
for mode in off on; do
  flags=()
  if [ "$mode" = on ]; then
    flags=(-DNV_TPK_NUVIO_HOME)
  fi
  cc tests/vertudo_pag.c "${flags[@]}" -Isrc -o "$work/test" -O1 -g
  echo "== paging parity flag=$mode"
  "$work/test"
done
