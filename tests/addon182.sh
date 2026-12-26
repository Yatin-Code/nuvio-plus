#!/usr/bin/env bash
# addon182.sh — regressao offline da paridade addonurl.h x addonRepository.js
# (Nuvio Plus 1.8.2, fatia 182). Sem rede, sem SDL, sem janela: so a camada de
# URL (canonicalizacao, Cinemeta, dedupe/chave e entrada invalida).
#
#   ./tests/addon182.sh
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/test"; rmdir "$tmp"' EXIT
cc -O1 -g -Isrc -pthread -o "$tmp/test" tests/addon182.c
"$tmp/test"
