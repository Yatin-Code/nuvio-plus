// Offline check for the names the pause overlay turns into chips.
#define NV_TPK_NUVIO_HOME
#include "../src/pausao.c"
#include <assert.h>

int main(void) {
  CatItem item = {0};
  char nomes[NV_NUVIO_PAUSA_CAST_MAX][128] = {{0}};
  strcpy(item.direcao, "Olivia Wilde");
  strcpy(item.elenco[0].nome, "Sam Rockwell");
  strcpy(item.elenco[1].nome, "Olivia Wilde");
  strcpy(item.elenco[2].nome, "olivia wilde");
  item.nElenco = 3;
  int n = pausaoElenco(&item, nomes);
  assert(n == 2);
  assert(!strcmp(nomes[0], "Olivia Wilde"));
  assert(!strcmp(nomes[1], "Sam Rockwell"));

  strcpy(item.escrita, "Olivia Wilde, Other Writer");
  n = pausaoElenco(&item, nomes);
  assert(n == 3);
  assert(!strcmp(nomes[1], "Other Writer"));

  item.nElenco = 0;
  assert(pausaoElenco(&item, nomes) == 2);
  item.direcao[0] = item.escrita[0] = 0;
  assert(pausaoElenco(&item, nomes) == 0);

  for (int i = 0; i < CAT_ELENCO_MAX; ++i)
    snprintf(item.elenco[i].nome, sizeof item.elenco[i].nome, "Person %d", i);
  item.nElenco = CAT_ELENCO_MAX;
  assert(pausaoElenco(&item, nomes) == NV_NUVIO_PAUSA_CAST_MAX);
  assert(!strcmp(nomes[7], "Person 7"));
  puts("Pause overlay cast: PASS");
  return 0;
}
