#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=gnu11 -O1 -g -Isrc "$@" tests/parental_lifecycle.c src/js.c \
  -lpthread -lm -o "$work/check"
"$work/check"
