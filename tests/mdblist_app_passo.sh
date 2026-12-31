#!/bin/bash
# App frame callback only; fake auth/cycle prevent network or user data access.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-app-passo.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections)
if [ "${TPK_HOME:-0}" = 1 ]; then flags+=(-DNV_TPK_NUVIO_HOME); fi
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/mdblist_app_passo.c -Wl,--gc-sections -o "$dir/test"
"$dir/test"
