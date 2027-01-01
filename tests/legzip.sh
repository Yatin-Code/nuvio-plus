#!/bin/bash
# O zip de legendas (src/legzip.c) contra a semantica do subtitleArchive.js do
# web. Fixtures montados aqui com o zlib; sem rede e sem GL.
#   bash tests/legzip.sh
set -eu
cd "$(dirname "$0")/.."
bin="${TMPDIR:-/tmp}/nuvio-legzip-tests"
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc -O1 -g ${flags[@]+"${flags[@]}"} -Wall -Wextra -Werror tests/legzip.c \
  -Isrc $(pkg-config --cflags zlib 2>/dev/null || true) -o "$bin" -lz
"$bin"
