#include <assert.h>
#include "../src/descoberta.c"
char *dados_caminho(char *d, unsigned n, const char *s) { (void)d; (void)n; (void)s; return NULL; }
const char *sessao_usuario(void) { return "test"; }
const char *ajustes_tmdb_idioma(void) { return "en"; }
int perfis_ativo(void) { return 1; }
void marco(const char *s) { (void)s; }

int main(void) {
  char id[32], *body;
  for (int i=0;i<200;i++) {
    snprintf(id,sizeof id,"tt%d",i);
    metaCacheGuardar(id,"{}");
  }
  body = metaCacheObter("tt0");
  assert(body && !strcmp(body,"{}"));
  free(body);
  metaCacheGuardar("tt200","{}");
  assert(!metaCacheObter("tt1"));
  body = metaCacheObter("tt0");
  assert(body); free(body);
  metaCacheGuardar("tt200","new");
  body = metaCacheObter("tt200");
  assert(body && !strcmp(body,"new")); free(body);
  char *large = malloc(256 * 1024);
  assert(large);
  memset(large,'x',256 * 1024 - 1);
  large[256 * 1024 - 1] = 0;
  for (int i=0;i<13;i++) {
    snprintf(id,sizeof id,"large%d",i);
    metaCacheGuardar(id,large);
  }
  free(large);
  assert(!metaCacheObter("large0"));
  body = metaCacheObter("large12");
  assert(body && strlen(body)==256 * 1024 - 1); free(body);
  puts("metadata LRU passed");
}
