#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -Isrc -Wall -Wextra tests/release_language.c src/fontefiltro.c src/linguas.c -o "$work/test"
"$work/test"
