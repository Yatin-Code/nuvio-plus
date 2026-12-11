#!/bin/bash
# Focused opt-in Nuvio movie detail check (tests/detail_nuvio.c).
#   bash tests/detail_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-detail-nuvio.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
flags=(-O1 -g -Isrc "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined -DNV_LINUX_DESKTOP)
# Same offline descoberta stub the existing detail_layout test uses.
cc "${flags[@]}" -Drede_baixar=buscar_fixture -c src/descoberta.c -o "$work/descoberta.o"
# Compile the shared objects in parallel and cache them between runs: ~360
# files serial at -O1 is minutes per run, and this script links two binaries.
# The flag array is written to the cache because bash cannot export arrays to
# the xargs workers (a silently empty array compiled the Tizen trailer branch
# into a desktop test once).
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
  # 03.6: expose the existing related-titles fixture hook so the More Like
  # This section can be checked with and without data; 21 uses the same
  # capture-only surface for studios.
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
  cp "$work/descoberta.o" "$cache/descoberta.o"
  printf '%s' "$shared" | xargs -P "${NV_JOBS:-$(nproc)}" -I {} bash -c 'build_one "$@"' _ {} \
    || { rm -f "$cache/stamp"; exit 1; }
  printf '%s' "$chave" > "$cache/stamp"
fi
# Cached objects are copied into the run directory so the cache stays
# immutable while the two links read them.
cp "$cache"/*.o "$work"/
objects=("$work/descoberta.o")
for source in $shared; do
  objects+=("$work/$(basename "$source" .c).o")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${flags[@]}" "${opt[@]}" -c src/pessoa.c -o "$work/pessoa-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c src/tmdbent.c -o "$work/tmdbent-$modo.o"
  # detail.c (included by the test) calls the flag-gated tex_cache parity
  # helpers (tex_obter_ajustada_topo) in on mode, so tex_cache.c must be
  # rebuilt per modo instead of reusing the flag-off shared object.
  cc "${flags[@]}" "${opt[@]}" -c src/tex_cache.c -o "$work/tex_cache-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c tests/detail_nuvio.c -o "$work/test-$modo.o"
  link_objects=()
  for object in "${objects[@]}"; do
    [ "$(basename "$object")" = tex_cache.o ] && continue
    link_objects+=("$object")
  done
  cc "${link_objects[@]}" "$work/tex_cache-$modo.o" "$work/pessoa-$modo.o" "$work/tmdbent-$modo.o" "$work/test-$modo.o" -o "$work/test-$modo" -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== detail_nuvio flag=$modo"
  "$work/test-$modo"
done
