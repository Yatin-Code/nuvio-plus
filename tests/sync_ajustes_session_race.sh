#!/bin/bash
# One offline in-flight session race with actual sync.c; no broad scenario loop.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-sync-session.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -DNV_PERFIL_SESSAO_FORTE -O1 -g -Isrc -Itests -pthread -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie); link+=(-no-pie); fi
cc "${flags[@]}" -include tests/sync_prioridade_inject.h -c src/sync.c -o "$dir/sync.o"
cc "${flags[@]}" "$dir/sync.o" tests/stub_contapend.c src/catordem.c src/catordemcache.c src/contacache.c src/js.c src/jsw.c tests/sync_prioridade.c "${link[@]}" -o "$dir/test"
nm "$dir/test" | awk '$2 == "T" && $3 == "perfis_sessao_geracao" {found=1} END {exit !found}'
mkdir "$dir/data"
NV_T_DIR="$dir/data" "$dir/test" settings-stale
