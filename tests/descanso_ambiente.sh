#!/bin/bash
# Checkpoint 31 (Ambient Mode): estado puro, rota/wake e descanso real.
#   bash tests/descanso_ambiente.sh                        # estado + rota
#   NUVIO_AMBIENTE_GL=1 bash tests/descanso_ambiente.sh    # + descanso real
#
# Usa o SDK local quando existir (NUVIO_HOST_SDK ou /tmp/opencode/nuvio-host-sdk)
# e cai no pkg-config do sistema. Os objetos ficam num cache por flags
# (NUVIO_AMBIENTE_OBJ, padrao ${TMPDIR}/nuvio-descanso-ambiente-obj): rodar de
# novo depois de editar um arquivo recompila so ele e quem inclui os .h novos.
# O teste GL precisa de contexto de video; sem ele os dois testes de estado e
# rota continuam valendo.
set -euo pipefail
cd "$(dirname "$0")/.."

sdk="${NUVIO_HOST_SDK:-/tmp/opencode/nuvio-host-sdk}"
if [ -d "$sdk/pkgconfig" ]; then
  export PKG_CONFIG_PATH="$sdk/pkgconfig:${PKG_CONFIG_PATH:-}"
  export LD_LIBRARY_PATH="$sdk/usr/lib64:${LD_LIBRARY_PATH:-}"
  sdklibs=(-L"$sdk/usr/lib64")
else
  sdklibs=()
fi
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf gl egl)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf gl egl)"

work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-descanso-ambiente.XXXXXX")
trap 'rm -rf "$work"' EXIT

# 1. Maquina de estados e KEYUP, sem GL/SDL.
cc tests/descanso_ambiente_estado.c -Isrc -DNV_TPK_NUVIO_HOME -o "$work/estado" -O1 -g -lm
"$work/estado"

# 2. app.c real (incluido pelo teste) + todas as fontes. Sem janela nem rede.
base=(-std=gnu11 -O1 -g -Isrc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME -DNV_LINUX_DESKTOP
      "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-format-truncation
      -Wno-macro-redefined)
cachekey=$(printf '%s' "${base[*]}" | cksum | cut -d' ' -f1)
objdir="${NUVIO_AMBIENTE_OBJ:-${TMPDIR:-/tmp}/nuvio-descanso-ambiente-obj}/$cachekey"
mkdir -p "$objdir"

objects=()
faltam=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c) continue;; esac
  object="$objdir/$(printf '%s' "$source" | tr '/' '_' | sed 's/\.c$/.o/')"
  objects+=("$object")
  if [ ! -e "$object" ] || [ "$source" -nt "$object" ] ||
     [ -n "$(find src -name '*.h' -newer "$object" -print -quit)" ]; then
    faltam+=("$source")
  fi
done
if [ "${#faltam[@]}" -gt 0 ]; then
  jobs="${NUVIO_BUILD_JOBS:-$(nproc 2>/dev/null || echo 2)}"
  printf '%s\n' "${faltam[@]}" | xargs -P "$jobs" -I{} sh -c '
    src="$1"; objdir="$2"; shift 2
    out="$objdir/$(printf "%s" "$src" | tr "/" "_" | sed "s/\.c$/.o/")"
    cc "$@" -c "$src" -o "$out"' _ {} "$objdir" "${base[@]}"
fi

# O teste de rota inclui app.c; o objeto pronto dele nao entra no link.
route_objects=()
for object in "${objects[@]}"; do
  case "$(basename "$object")" in src_app.o) continue;; esac
  route_objects+=("$object")
done
cc "${base[@]}" tests/descanso_ambiente_rota.c "${route_objects[@]}" \
  -o "$work/rota" -lm -lz -lpthread -ldl "${sdklibs[@]}" "${sdlLibs[@]}"
SDL_VIDEODRIVER=dummy "$work/rota"

# 3. Descanso real com GL (opcional): loop, amostra local e wake.
if [ "${NUVIO_AMBIENTE_GL:-0}" = "1" ]; then
  # Aqui o app.c nao esta incluido pelo teste: entra o objeto pronto.
  cc "${base[@]}" tests/descanso_wake.c "${objects[@]}" \
    -o "$work/wake" -lm -lz -lpthread -ldl "${sdklibs[@]}" "${sdlLibs[@]}"
  mkdir -p "$work/dados"
  NUVIO_DADOS="$work/dados" "$work/wake"
fi
