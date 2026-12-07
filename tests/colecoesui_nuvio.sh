#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp "${TMPDIR:-/tmp}/nuvio-colecoesui.XXXXXX")
trap 'rm -f "$tmp"' EXIT
cc -std=c11 -Wall -Wextra -Isrc tests/colecoesui_nuvio.c -o "$tmp"
"$tmp"
