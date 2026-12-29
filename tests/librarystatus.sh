#!/bin/bash
# Status da biblioteca da conta (T021/T022): o push LER-MESCLAR-ESCREVER do
# contapend.c nao pode apagar status/status_updated_at das linhas remotas.
# Servidor falso em tests/librarystatus.c; vistoep/js/jsw/contapend de verdade.
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-librarystatus-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  if [ "${SANITIZE:-0}" = 1 ]; then opt+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
  cc -O1 -g -Wall -Wextra -Isrc -Wno-deprecated-declarations -Wno-macro-redefined \
    "${opt[@]}" src/contapend.c tests/stub_account_identity.c src/vistoep.c src/js.c src/jsw.c tests/librarystatus.c \
    -o "$tmp/librarystatus-$modo" -lpthread
  echo "== librarystatus flag=$modo"
  "$tmp/librarystatus-$modo"
done
echo "librarystatus.sh: ok"
