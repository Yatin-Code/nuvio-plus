/* One good primary and three extra workers. A 206 alone cannot prove success. */
#include "streamfitdiag.h"
#include "redemarca.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void rede_resposta_limpar(RedeResposta *r) { (void)r; }

int rede_pedir(const RedePedido *p, RedeResposta *r) {
  long start = 0;
  assert(sscanf(p->cabecalhos[0], "Range: bytes=%ld-", &start) == 1);
  const long stride = 256L * 1024 * 1024;
  assert(start >= 1000 && (start - 1000) % stride == 0);
  long worker = (start - 1000) / stride;
  assert(worker < 4);
  memset(r, 0, sizeof *r);
  r->status = worker == 3 ? 200 : 206;
  r->prefixo[0] = 1;
  r->n_prefixo = 1;
  RedeIntervalo sample = { .bytes = 10000U << worker, .ms = 1000, .completa = 1 };
  r->bytes_fio = sample.bytes;
  p->intervalo(&sample, p->intervalo_usuario);
  return worker != 2; /* transfer failed after a full interval */
}

int main(void) {
  redemarca_observar(1, 1);
  StreamfitDiagControle ctl = { .rede = redemarca_atual() };
  RedeVazao result;
  int rates[4] = {0};
  int n = streamfitdiag_medir("https://example.invalid/file", NULL, 2, 1000,
      1000000, &ctl, rates, 4, &result, NULL, 0);
  /* Only the primary and the successful partial response contribute. */
  assert(n == 1 && rates[0] == 240 && result.bytes == 30000);
  return 0;
}
