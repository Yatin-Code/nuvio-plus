#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
task_tmp=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-custom-theme-test.XXXXXX")
trap 'rm -rf "$task_tmp"' EXIT
read -r -a cflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf glesv2 egl zlib)"
read -r -a libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf glesv2 egl zlib)"
for mode in off on; do
  extra=()
  if [[ "$mode" == on ]]; then extra+=(-DNV_TPK_NUVIO_HOME); fi
  cache_var="NUVIO_SETTINGS_OBJECT_DIR_${mode^^}"
  cache_dir="${!cache_var:-}"
  objects=()
  if [[ -n "$cache_dir" ]]; then
    if [[ ! -d "$cache_dir" ]]; then
      echo "$cache_var must name a fresh same-flag object directory" >&2
      exit 2
    fi
    for object in "$cache_dir"/*.o; do
      [[ -e "$object" ]] || continue
      objects+=("$object")
    done
  else
    object_dir="$task_tmp/$mode-objects"
    mkdir -p "$object_dir"
    for source in src/*.c src/dts/*.c; do
      case "$source" in src/main.c|src/ajustes.c|src/teclado.c) continue;; esac
      object="$object_dir/$(basename "$source" .c).o"
      cc -std=gnu11 -DNV_LINUX_DESKTOP -DNV_TESTE_HOME "${extra[@]}" -Isrc -O1 -g \
        "${cflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined -c "$source" -o "$object"
      objects+=("$object")
    done
  fi
  filtered=()
  for object in "${objects[@]}"; do
    case "$object" in */ajustes.o|*/main.o|*/teclado.o) continue;; esac
    filtered+=("$object")
  done
  cc -std=gnu11 -DNV_LINUX_DESKTOP -DAJUSTES_TESTE "${extra[@]}" -Isrc -O1 -g \
    -ffunction-sections -fdata-sections tests/settings_custom_nuvio.c src/teclado.c \
    "${filtered[@]}" "${cflags[@]}" -Wl,--gc-sections -o "$task_tmp/$mode" \
    "${libs[@]}" -ldl -pthread -lm -w
  "$task_tmp/$mode"
done
