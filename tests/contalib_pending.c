// Real account snapshot + journal, with fake catalog and storage/network.
#define main contapend_fixture_main
#include "contapend.c"
#undef main
#include "contalib.h"
#include "ajustes.h"

static int removed;
int ajustes_fonte_biblioteca(void) { return AJ_SALVOS_LOCAL; }
const char *i18n(const char *s) { return s; }
int cat_indice_por_imdb(const char *id) { (void)id; return -1; }
void cat_definir_na_lista(int i, int v) { (void)i; (void)v; }
void salvos_remover_remoto(const char *id) { if (!strcmp(id, "tt0000001")) removed++; }

int main(void) {
  const char *first = "[{\"content_id\":\"tt0000001\",\"content_type\":\"movie\"}]";
  const char *other = "[{\"content_id\":\"tt0000002\",\"content_type\":\"movie\"}]";
  zerar(); contapend_relogio(relogio); contapend_sem_fio(1);
  assert(contalib_ler_biblioteca(first) == 1);
  assert(contapend_lista("tt0000001", "movie", "Film", "", 1) == 1);
  assert(contalib_ler_biblioteca(other) == 1 && removed == 0);
  // Once the journal is forgotten, the same snapshot removal is applied.
  assert(contalib_ler_biblioteca(first) == 1);
  contapend_esquecer(); free(disco); disco = NULL;
  assert(contalib_ler_biblioteca(other) == 1 && removed == 1);
  contalib_esquecer(); zerar(); puts("contalib_pending: PASS");
  return 0;
}
