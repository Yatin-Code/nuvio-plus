#!/bin/bash
# Jornal da conta (contapend.c): vistos e Salvos marcados na TV chegam ao
# perfil da conta sem nunca subir lista que apague dado remoto. Servidor falso
# com estado em tests/contapend.c; vistoep/js/jsw de verdade.
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-contapend-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc -O1 -g -Wall -Wextra -Isrc -Wno-deprecated-declarations -Wno-macro-redefined \
    "${opt[@]}" src/contapend.c tests/stub_account_identity.c src/vistoep.c src/js.c src/jsw.c tests/contapend.c \
    -o "$tmp/contapend-$modo" -lpthread
  echo "== contapend flag=$modo"
  if [ "$#" -gt 0 ]; then
    "$tmp/contapend-$modo" "$@"
  else
    rc=0
    "$tmp/contapend-$modo" stale || rc=1
    "$tmp/contapend-$modo" readback || rc=1
    "$tmp/contapend-$modo" missing || rc=1
    "$tmp/contapend-$modo" retry || rc=1
    "$tmp/contapend-$modo" progress || rc=1
    "$tmp/contapend-$modo" || rc=1
    [ "$rc" -eq 0 ]
  fi
done
