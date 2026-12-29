#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-quota.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -shared -fPIC \
  tests/dados_quota_preload.c -ldl -o "$dir/quota.so"
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -pthread \
  src/dados.c tests/dados_quota_reclaim.c -Isrc -o "$dir/quota-test"
NUVIO_DADOS="$dir/data" NUVIO_QUOTA_CAP=4096 \
  LD_PRELOAD="$dir/quota.so" "$dir/quota-test"
