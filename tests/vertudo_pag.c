// Filmografia (Linha do tempo) de um diretor: o catalogo vem em paginas de 15 e
// a pagina 2 traz Reservoir Dogs (1992). Com o foco no primeiro cartao a tela
// nunca pedia a pagina 2, entao a linha do tempo comecava em 1994.
#include <assert.h>
#include <stdio.h>
#include "../src/vertudo_pag.h"

#define TOTAL 20
#define PAGINA 15
static const int anos[TOTAL] = {1994,1995,1997,2003,2004,2007,2007,2009,2012,2015,
                                2019,2004,2005,2007,2007,1992,1992,1993,1996,2001};

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  assert(vertudo_seeall_colunas(1824.0f, 248.0f, 16.0f, 8) == 6);
  assert(vertudo_seeall_colunas(1800.0f, 248.0f, 16.0f, 8) == 6);
  assert(vertudo_seeall_colunas(1200.0f, 248.0f, 16.0f, 8) == 4);
  assert(vertudo_seeall_colunas(200.0f, 248.0f, 16.0f, 8) == 1);
  // Six-column See All navigation: hard edges stay put and vertical focus
  // keeps its column, clamping it only when the last row is incomplete.
  assert(vertudo_seeall_movimento(20, 0, 6, -1) == 0);
  assert(vertudo_seeall_movimento(20, 5, 6, 1) == 5);
  assert(vertudo_seeall_movimento(20, 2, 6, 2) == 8); // unseen row keeps its column
  assert(vertudo_seeall_movimento(20, 5, 6, 2) == 11);
  assert(vertudo_seeall_movimento(20, 8, 6, -2) == 2);
  assert(vertudo_seeall_movimento(20, 16, 6, 2) == 19); // clamp to short row
  assert(vertudo_seeall_movimento(20, 19, 6, -2) == 13); // up from the short row keeps column 1
  assert(vertudo_seeall_movimento(0, 0, 6, 2) == 0);
#endif
  int n = PAGINA, fim = 0, foco = 0;
  for (int quadro = 0; quadro < 50; quadro++) {
    if (vertudo_quer_mais(1, n, foco, 600, 0, fim, 0)) {
      n = TOTAL;     // a pagina 2 chega
      fim = 1;       // e o catalogo acaba
    }
  }
  int min = 9999;
  for (int i = 0; i < n; i++) if (anos[i] < min) min = anos[i];
  printf("titulos=%d primeiro_ano=%d\n", n, min);
  assert(min == 1992);
  // grade comum (nao cronologica) continua so pedindo perto do fim
  assert(!vertudo_quer_mais(0, 15, 0, 600, 0, 0, 0));
  assert(vertudo_quer_mais(0, 15, 5, 600, 0, 0, 0));
  assert(!vertudo_quer_mais(1, 15, 0, 600, 1, 0, 0));
  assert(!vertudo_quer_mais(1, 15, 0, 600, 0, 1, 0));
  assert(!vertudo_quer_mais(1, 600, 0, 600, 0, 0, 0));
  puts("vertudo paginas: PASS");
  return 0;
}
