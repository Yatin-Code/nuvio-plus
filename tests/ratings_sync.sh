#!/bin/bash
# Focused canonical ratings import/export helpers, fake unrelated services.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "/tmp/nuvio-ratings-sync.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -DNV_TPK_NUVIO_HOME -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections)
if [ "${EXPORT_SYNC:-0}" = 1 ]; then flags+=(-DTEST_EXPORT_SYNC); fi
if [ "${FULL_SYNC:-0}" = 1 ]; then flags+=(-DTEST_FULL_SYNC -DTEST_EXPORT_SYNC); fi
if [ "${DEVICE_EXPORT:-0}" = 1 ]; then flags+=(-DTEST_DEVICE_EXPORT -DTEST_EXPORT_SYNC); fi
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
sources=(tests/ratings_sync.c src/js.c src/jsw.c)
extra_link=()
if [ "${REAL_DISK:-0}" = 1 ]; then
  flags+=(-DTEST_REAL_DISK)
  sources+=(src/dados.c)
  extra_link+=(-Wl,--wrap=dados_aparelho_id)
  if [ "${FULL_SYNC:-0}" = 1 ]; then extra_link+=(-Wl,--wrap=dados_ler -Wl,--wrap=dados_ler_verificado -Wl,--wrap=dados_gravar -Wl,--wrap=dados_apagar -Wl,--wrap=rename); fi
  mkdir "$dir/data"
fi
if [ "${REAL_RULE:-0}" = 1 ]; then flags+=(-DTEST_REAL_RULE -DTEST_EXPORT_SYNC); sources+=(src/fonteregra.c); fi
cc "${flags[@]}" "${sources[@]}" -Wl,--gc-sections -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=strndup -Wl,--wrap=strdup "${extra_link[@]}" -o "$dir/test" -lpthread -lm
if [ "${REAL_DISK:-0}" = 1 ]; then NUVIO_DADOS="$dir/data" "$dir/test"; else "$dir/test"; fi
