#!/bin/bash
# Focused host route test for Settings -> Content & Discovery -> Media Servers.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-settings-media.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
export NUVIO_DADOS="$work/data"
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
flags=(-O1 -g -Isrc "${sdlCflags[@]}" -DNV_LINUX_DESKTOP -DNV_TESTE_HOME -Wno-deprecated-declarations -Wno-macro-redefined)
for mode in off on; do
  mode_flags=()
  [ "$mode" = on ] && mode_flags=(-DNV_TPK_NUVIO_HOME)
  objects=()
  mode_dir="$work/$mode"
  mkdir -p "$mode_dir"
  cache_var="NUVIO_SETTINGS_OBJECT_DIR_${mode^^}"
  cache_dir="${!cache_var:-}"
  if [ -n "$cache_dir" ]; then
    if [ ! -d "$cache_dir" ]; then
      echo "$cache_var must name a fresh same-flag object directory" >&2
      exit 2
    fi
    for object in "$cache_dir"/*.o; do
      [ -e "$object" ] || continue
      case "$(basename "$object")" in ajustes.o|main.o|teclado.o|test*.o) continue ;; esac
      objects+=("$object")
    done
  else
    for source in src/*.c src/dts/*.c; do
      case "$source" in src/main.c|src/ajustes.c|src/teclado.c) continue;; esac
      object="$mode_dir/$(basename "$source" .c).o"
      cc "${flags[@]}" "${mode_flags[@]}" -c "$source" -o "$object"
      objects+=("$object")
    done
  fi
  cc "${flags[@]}" "${mode_flags[@]}" -DAJUSTES_TESTE -c src/teclado.c -o "$mode_dir/teclado-test.o"
  cc "${flags[@]}" "${mode_flags[@]}" -DAJUSTES_TESTE tests/settings_media_servers_nuvio.c -o "$mode_dir/test.o" -c
  objects+=("$mode_dir/teclado-test.o")
  cc "${objects[@]}" "$mode_dir/test.o" -o "$mode_dir/test" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== settings Media Servers flag=$mode"
  "$mode_dir/test"
done
