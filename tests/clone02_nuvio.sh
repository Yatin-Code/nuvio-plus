#!/bin/bash
# CLONE-02 — host checks for the opt-in 1.4.9 Settings shell, both modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-clone02.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
export NUVIO_DADOS="$work/data"
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc "${sdlCflags[@]}"
      -DNV_LINUX_DESKTOP -DNV_TESTE_HOME
      -Wno-deprecated-declarations -Wno-macro-redefined)
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cache_var="NUVIO_SETTINGS_OBJECT_DIR_${modo^^}"
  cache_dir="${!cache_var:-}"
  modoObjects=()
  if [ -n "$cache_dir" ]; then
    if [ ! -d "$cache_dir" ]; then
      echo "$cache_var must name an existing same-flag object directory" >&2
      exit 2
    fi
    for object in "$cache_dir"/*.o "$cache_dir"/dts/*.o; do
      [ -e "$object" ] || continue
      case "$(basename "$object")" in ajustes.o|experiencia.o|test*.o) continue ;; esac
      modoObjects+=("$object")
    done
  else
    # Build a full dependency set with the same feature flag as the test.
    for source in src/*.c src/dts/*.c; do
      case "$source" in src/main.c|src/ajustes.c|src/experiencia.c) continue;; esac
      object="$work/$modo-$(basename "$source" .c).o"
      cc "${base[@]}" "${opt[@]}" -c "$source" -o "$object"
      modoObjects+=("$object")
    done
  fi
  # ajustes.c is included in the test TU; compile the profile helper in this mode.
  expObject="$work/$modo-experiencia.o"
  cc "${base[@]}" "${opt[@]}" -c src/experiencia.c -o "$expObject"
  modoObjects+=("$expObject")
  cc "${base[@]}" "${opt[@]}" -c tests/clone02_nuvio.c -o "$work/test-$modo.o"
  cc "${modoObjects[@]}" "$work/test-$modo.o" -o "$work/test-$modo" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== clone02 flag=$modo"
  "$work/test-$modo"
done
