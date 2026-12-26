#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home182.XXXXXX")
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home182-dados.XXXXXX")
trap 'rm -rf "$work" "$NUVIO_DADOS"' EXIT
export NUVIO_DADOS

read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O0 -Isrc "${sdlCflags[@]}" -Wno-deprecated-declarations)
gl=(-lGL)
gc=(-Wl,-dead_strip)
if [[ "$(uname -s)" == Linux ]]; then
  base+=(-DNV_LINUX_DESKTOP)
  gl=(-lGLESv2)
  gc=(-Wl,--gc-sections)
fi

echo "== home182_empty"
cc -O1 -Isrc "${sdlCflags[@]}" -ffunction-sections -fdata-sections \
  src/homevazio.c src/qr.c tests/home182_empty.c \
  "${gc[@]}" -o "$work/empty"
"$work/empty"

sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/home.c) continue;; esac
  sources+=("$source")
done

for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  objdir="$work/obj-$modo"
  mkdir -p "$objdir"
  printf '%s\n' "${sources[@]}" | xargs -P "$(nproc 2>/dev/null || echo 4)" -I{} sh -c '
    src="$1"
    shift
    out="$1/$(echo "$src" | tr "/" "_").o"
    shift
    cc -c "$@" "$src" -o "$out"
  ' _ {} "$objdir" "${base[@]}" "${opt[@]}"
  cc "${base[@]}" "${opt[@]}" "$objdir"/*.o tests/home182.c \
    -o "$work/home182-$modo" -lm -lz -pthread "${gl[@]}" "${sdlLibs[@]}"
  echo "== home182 flag=$modo"
  "$work/home182-$modo"
done
