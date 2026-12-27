#!/bin/bash
# Offline Nuvio Plus 1.8.2 detail parity test (tests/detail182.c).
#   bash tests/detail182.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-detail182.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
flags=(-O1 -g -Isrc "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined -DNV_LINUX_DESKTOP)
cache="${TMPDIR:-/tmp}/nuvio-detail-nuvio-objects"
mkdir -p "$cache"
{ printf 'flags=('; printf '%q ' "${flags[@]}"; printf ')\n'; } > "$cache/flags.sh"
export cache
build_one() {
  source=$1
  # shellcheck disable=SC1091
  . "$cache/flags.sh"
  object="$cache/$(basename "$source" .c).o"
  extra=()
  [ "$source" = src/extras.c ] && extra=(-DNV_SHOT_HOOKS)
  cc "${flags[@]}" "${extra[@]}" -c "$source" -o "$object" || exit 1
}
export -f build_one
if command -v sha256sum >/dev/null 2>&1; then hashcmd=(sha256sum); else hashcmd=(shasum -a 256); fi
shared=""
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/detail.c|src/descoberta.c|src/pessoa.c|src/tmdbent.c) continue;; esac
  shared+="$source"$'\n'
done
chave=$( { printf 'v2\n'; printf '%s\n' "${flags[@]}"; printf '%s' "$shared" | xargs "${hashcmd[@]}"; } | "${hashcmd[@]}" | cut -d' ' -f1 )
if [ ! -f "$cache/stamp" ] || [ "$(cat "$cache/stamp")" != "$chave" ]; then
  rm -f "$cache"/*.o "$cache/stamp"
  printf '%s' "$shared" | xargs -P "${NV_JOBS:-$(nproc)}" -I {} bash -c 'build_one "$@"' _ {} \
    || { rm -f "$cache/stamp"; exit 1; }
  printf '%s' "$chave" > "$cache/stamp"
fi
cp "$cache"/*.o "$work"/
objects=()
for source in $shared; do
  objects+=("$work/$(basename "$source" .c).o")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${flags[@]}" "${opt[@]}" -Drede_baixar=buscar_fixture -c src/descoberta.c -o "$work/descoberta-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c src/pessoa.c -o "$work/pessoa-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c src/tmdbent.c -o "$work/tmdbent-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c tests/detail182.c -o "$work/test-$modo.o"
  cc "$work/descoberta-$modo.o" "${objects[@]}" "$work/pessoa-$modo.o" "$work/tmdbent-$modo.o" "$work/test-$modo.o" -o "$work/test-$modo" -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== detail182 flag=$modo"
  "$work/test-$modo"
done
