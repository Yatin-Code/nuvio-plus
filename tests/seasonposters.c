// O POSTER DE CADA TEMPORADA (S073): guarda/le por (serie, temporada), a
// renovacao move para a frente da janela, o LRU despacha o velho, a escrita
// vazia nao cria entrada e o esquecer zera.
//
//   bash tests/seasonposters.sh
#include "../src/seasonposters.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  char url[256];
  // Guarda e le.
  seasonposters_guarda(11, 1, "/abc1.jpg");
  assert(seasonposters_ler(11, 1, url, sizeof url) == 1);
  assert(!strcmp(url, "/abc1.jpg"));
  // Temporada diferente da mesma serie: entrada propria.
  seasonposters_guarda(11, 2, "/abc2.jpg");
  assert(seasonposters_ler(11, 2, url, sizeof url) == 1 && !strcmp(url, "/abc2.jpg"));
  assert(seasonposters_ler(11, 1, url, sizeof url) == 1 && !strcmp(url, "/abc1.jpg"));
  // Outra serie, mesma temporada: tambem propria.
  seasonposters_guarda(22, 1, "/xyz.jpg");
  assert(seasonposters_ler(22, 1, url, sizeof url) == 1 && !strcmp(url, "/xyz.jpg"));
  // Renovacao sobrescreve (a temporada re-montada com URL nova).
  seasonposters_guarda(11, 1, "/abc1-nova.jpg");
  assert(seasonposters_ler(11, 1, url, sizeof url) == 1 && !strcmp(url, "/abc1-nova.jpg"));
  // A ausente: 0, sem lixo no destino.
  assert(seasonposters_ler(11, 9, url, sizeof url) == 0 && !url[0]);
  assert(seasonposters_ler(0, 1, url, sizeof url) == 0);
  // A escrita vazia nao cria nem apaga.
  seasonposters_guarda(33, 1, "");
  assert(seasonposters_ler(33, 1, url, sizeof url) == 0);
  // LRU: mais do que o teto, o mais velho sai e o recente fica.
  { int i;
    char nome[64];
    for (i = 0; i < 40; i++) {
      snprintf(nome, sizeof nome, "/serie-%d.jpg", i);
      seasonposters_guarda(100 + i, 1, nome);
    }
    assert(seasonposters_ler(100, 1, url, sizeof url) == 0);     // o primeiro saiu
    assert(seasonposters_ler(139, 1, url, sizeof url) == 1);     // o ultimo esta
    // O acesso recente sobrevive ao despacho (o hit remarca).
    assert(seasonposters_ler(139, 1, url, sizeof url) == 1); }
  // O esquecer zera tudo.
  seasonposters_esquecer();
  assert(seasonposters_ler(11, 1, url, sizeof url) == 0);
  assert(seasonposters_ler(139, 1, url, sizeof url) == 0);
  puts("seasonposters: ok");
  return 0;
}
