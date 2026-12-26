#!/bin/bash
# Offline Nuvio Plus 1.8.2 profile switching, PIN lock cache and isolation tests.
set -euo pipefail
cd "$(dirname "$0")/.."

work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-profile182.XXXXXX")
trap 'rm -rf "$work"' EXIT

flags=(-O1 -g -Isrc -DNV_PERFILSEL_TEST -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME
       -ffunction-sections -fdata-sections -pthread -Wno-deprecated-declarations -Wno-macro-redefined)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
gc=(-Wl,--gc-sections)
if [ "$(uname -s)" = Darwin ]; then gc=(-Wl,-dead_strip); fi

echo "== profile182_test (src/perfilsel.c)"
cc "${flags[@]}" "${sdlCflags[@]}" tests/profile182_test.c "${gc[@]}" -lm -o "$work/profile182_test"
"$work/profile182_test"

echo "== profile182_cont (src/perfilcont.c)"
cc "${flags[@]}" src/progresso.c src/perfilcont.c tests/profile182_cont.c "${gc[@]}" -o "$work/profile182_cont"
"$work/profile182_cont"

{
  echo "== profile182_lockcache (src/perfis.c)"
  cc "${flags[@]}" src/perfis.c src/js.c src/jsw.c tests/profile182_lockcache.c "${gc[@]}" -o "$work/profile182_lockcache"
  d1="$work/d1"; mkdir "$d1"
  NUVIO_TESTE_DIR="$d1" "$work/profile182_lockcache" seed
  NUVIO_TESTE_DIR="$d1" "$work/profile182_lockcache" locks_fail
  d2="$work/d2"; mkdir "$d2"
  NUVIO_TESTE_DIR="$d2" "$work/profile182_lockcache" set_pin_cache
  NUVIO_TESTE_DIR="$d2" "$work/profile182_lockcache" set_pin_reload
  NUVIO_TESTE_DIR="$d1" "$work/profile182_lockcache" check_preserved
  NUVIO_TESTE_DIR="$d2" "$work/profile182_lockcache" clear_reload
}
