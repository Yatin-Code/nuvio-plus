#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# T028: o freio do Supabase (nuvem.c) e o Retry-After por pedido (rede.c).
#   - o freio dobra por falha e trava no teto (FREIO_MAX);
#   - nuvem_ok limpa o freio e as falhas;
#   - o Retry-After de terceiros so preenche o campo do PROPRIO pedido
#     (CacaCab.retry) — nao toca no freio do Supabase (isolamento);
#   - cabecalhos fragmentados/sem valor nao inventam segundos.
# Sem rede e sem janela. Extrai as funcoes de src com o padrao de
# tests/vertudo_estado.sh.
set -eu
cd "$(dirname "$0")/.."
python3 - <<'PY'
from pathlib import Path

def span(src, start_marker, end_marker):
    a = src.index(start_marker)
    b = src.index(end_marker, a)
    return src[a:b]

nv = Path('src/nuvem.c').read_text()
# So o que o freio usa: defines/estaticos + as tres funcoes (nada de rede).
a = nv.index('#define FREIO_MIN')
b = nv.index('\n', nv.index('static int  falhas = 0;'))
freio = nv[a:b] + '\n'
for fn in ('void nuvem_falhou(void) {', 'void nuvem_ok(void) {', 'int nuvem_freio_ativo(void) {'):
    i = nv.index(fn)
    freio += nv[i:nv.index('\n}\n', i) + 3] + '\n'
# o trecho original usa time(NULL); no teste o tempo e controlado.
freio = freio.replace('(long)time(NULL)', '(long)falsoTempo()')

rd = Path('src/rede.c').read_text()
retryseg = span(rd, 'static int retrySegundos', '\n}\n') + '}\n'
caca = span(rd, 'typedef struct { char *dst; unsigned tam; int *retry; } CacaCab;',
            'static size_t receberCab')
receber = span(rd, 'static size_t receberCab(void *dados, size_t tam, size_t qtd, void *u) {',
               '\n}\n') + '}\n'

code = '''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <time.h>
static long agoraFalso = 1000000;
static long falsoTempo(void) { return agoraFalso; }
#define time(t) falsoTempo()
''' + freio + '''
#undef time

// Isolamento estrutural: o freio do Supabase nao conhece o cabecalho de
// terceiros. Compilar as duas partes no mesmo binario e a prova barata:
// nuvem_falhou() nunca le CacaCab.retry (o trecho extraido nao referencia).
static time_t (*curl_getdate_fn)(const char *, const time_t *) = 0;
''' + retryseg + caca + receber + '''
int main(void) {
  // 1. Uma falha: freio curto (FREIO_MIN) e ativo.
  nuvem_falhou();
  assert(nuvem_freio_ativo());
  agoraFalso += 4; assert(nuvem_freio_ativo());    // 5 s ainda nao passaram
  agoraFalso += 2; assert(!nuvem_freio_ativo());   // expirou

  // 2. Dobrar por falha, TRAVAR no teto: 30 falhas nao passam de FREIO_MAX.
  agoraFalso = 2000000;
  for (int i = 0; i < 30; i++) nuvem_falhou();
  agoraFalso += FREIO_MAX - 1; assert(nuvem_freio_ativo());
  agoraFalso += 1; assert(!nuvem_freio_ativo());   // expira exatamente no teto

  // 3. nuvem_ok zera freio e contagem: a proxima falha volta ao FREIO_MIN.
  agoraFalso = 3000000;
  for (int i = 0; i < 10; i++) nuvem_falhou();
  nuvem_ok();
  assert(!nuvem_freio_ativo());
  nuvem_falhou();
  agoraFalso += FREIO_MIN; assert(!nuvem_freio_ativo());   // freio curto de novo
  agoraFalso -= FREIO_MIN - (FREIO_MIN - 1);

  // 4. Retry-After por pedido: segundos puros, borda INT_MAX, lixo = 0.
  assert(retrySegundos("30\\r\\n", 4) == 30);
  assert(retrySegundos(" 12 ", 4) == 12);
  assert(retrySegundos("abc", 3) == 0);            // sem curl no teste: data nao
  assert(retrySegundos("", 0) == 0);
  assert(retrySegundos("99999999999999999999", 20) == INT_MAX);
  assert(retrySegundos("12x", 3) == 0);            // digitos misturados: recusa

  // 5. receberCab: o Retry-After so escreve no retry DO PROPRIO pedido, e um
  //    novo HTTP/ zera o campo antes de reparsear (sem herdar do anterior).
  int retryA = 0, retryB = 0;
  char dstA[8], dstB[8];
  CacaCab a = { dstA, sizeof dstA, &retryA };
  CacaCab b = { dstB, sizeof dstB, &retryB };
  receberCab((void *)"HTTP/1.1 429 Too Many Requests\\r\\n", 32, 1, &a);
  receberCab((void *)"Retry-After: 7\\r\\n", 16, 1, &a);
  assert(retryA == 7 && retryB == 0);              // terceiros nao tocam no Supabase
  receberCab((void *)"HTTP/1.1 200 OK\\r\\n", 17, 1, &a);
  assert(retryA == 0);                             // resposta nova zera o campo
  receberCab((void *)"Retry-After:\\r\\n", 14, 1, &b);
  assert(retryB == 0);                             // vazio: nada inventado

  puts("nuvem freio: teto, nuvem_ok, isolamento do Retry-After por pedido PASS");
  return 0;
}
'''
Path('/tmp/nuvio-nuvem-freio.c').write_text(code)
print("extracted", len(freio), len(retryseg), len(caca), len(receber))
PY
bin="$(mktemp "${TMPDIR:-/tmp}/nuvio-nuvem-freio.XXXXXX")"
trap 'rm -f "$bin"' EXIT
flags=(-O1 -g)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" /tmp/nuvio-nuvem-freio.c -Isrc -o "$bin" -Wall -Wextra -Wno-unused-parameter 2>&1 | { grep -E "error|nuvem_freio" || true; }
"$bin"
