// Exercise native TPK callbacks with a fake video backend, without a TV.
#include "../src/player.c"
#include <assert.h>

static unsigned failures, seeks;
unsigned video_busca_falhas(void) { return failures; }
int video_busca_em_voo(void) { return 0; }
double video_pos(void) { return 0; }
void video_buscar(double seconds) { assert(seconds == 42); seeks++; }

int main(void) {
  comVideo = 1;
  fonteAcaoInvalidar();
  vooGer = fonteAcaoGeracao;
  vooAtivo = 1;
  vooAlvo = 42;
  failures++;
  vooPasso(1000);
  assert(vooRetryEm && !seeks);
  Uint32 deadline = vooRetryEm;
  fonteAcaoInvalidar();
  vooPasso(deadline);
  assert(!vooAtivo && !vooRetryEm && !seeks);

  // Same failure on the current source must still retry exactly once.
  vooGer = fonteAcaoGeracao;
  vooAtivo = 1;
  vooTentativas = 0;
  failures++;
  vooPasso(2000);
  assert(vooRetryEm);
  deadline = vooRetryEm;
  vooPasso(deadline - 1);
  assert(!seeks);
  vooPasso(deadline);
  assert(seeks == 1 && !vooRetryEm);

  // Losing the video pipeline cancels even an already scheduled retry.
  failures++;
  vooPasso(3000);
  assert(vooRetryEm);
  comVideo = 0;
  vooPasso(vooRetryEm);
  assert(!vooAtivo && !vooRetryEm && seeks == 1);
  puts("ok player182 stale seek");
}
