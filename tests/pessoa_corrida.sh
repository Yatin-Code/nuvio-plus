#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# #205: latest actor wins; failed resolution/fetch can be retried.
# 20: loading window and explicit Retry (both modes, like detail_nuvio.sh).
set -euo pipefail
cd "$(dirname "$0")/.."
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  flags=()
  if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
  cc ${flags[@]+"${flags[@]}"} "${opt[@]}" tests/pessoa_corrida.c src/js.c \
    -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -o "${TMPDIR}/nuvio-pessoa-corrida-tests-$modo" -O1 -g \
    -Wall -Wno-deprecated-declarations -Wno-macro-redefined
  echo "== pessoa_corrida flag=$modo"
  "${TMPDIR}/nuvio-pessoa-corrida-tests-$modo" | grep -F 'ok'
done
