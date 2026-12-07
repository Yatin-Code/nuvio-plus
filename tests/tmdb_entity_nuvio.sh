#!/bin/bash
# 21: TMDB production-company / network folder construction (opt-in).
#   bash tests/tmdb_entity_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tmdb-entity.XXXXXX")
trap 'rm -rf "$work"' EXIT
for modo in off on; do
  if [ "$modo" = on ]; then
    cc -O1 -g -std=gnu11 -Wall -Wextra -Werror -Isrc -DNV_TPK_NUVIO_HOME \
       src/tmdbent.c tests/tmdb_entity_nuvio.c -o "$work/test-$modo"
    "$work/test-$modo"
  else
    # Sem a flag o modulo fica vazio: compilar e o suficiente para provar que
    # o build Legacy nao ganhou dependencia nem codigo ativo.
    cc -O1 -g -std=gnu11 -Wall -Wextra -Werror -Isrc \
       -c src/tmdbent.c -o "$work/tmdbent-off.o"
    echo "tmdb_entity off: compiled"
  fi
done
