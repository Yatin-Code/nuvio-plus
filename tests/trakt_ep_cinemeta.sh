#!/bin/bash
# #356: episodio "a seguir" ausente na ficha do Nuvio mas presente no Cinemeta.
#   bash tests/trakt_ep_cinemeta.sh
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-trakt-ep.XXXXXX")
trap 'rm -rf "$dir"' EXIT
gc=-Wl,-dead_strip
if [ "$(uname -s)" != Darwin ]; then gc=-Wl,--gc-sections; fi
cc "$@" -ffunction-sections -fdata-sections src/trakt.c src/metaep.c tests/stub_fichameta.c src/js.c src/metaprov.c tests/trakt_ep_cinemeta.c \
  -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -o "$dir/teste" -O1 -g -Wall -Wextra "$gc" -lpthread
TZ=Asia/Tokyo "$dir/teste" | tail -3
TZ=America/New_York "$dir/teste" 2027-01-13T05:00:00Z | tail -3
TZ=Asia/Tokyo "$dir/teste" 2027-01-12T15:00:00Z | tail -3
