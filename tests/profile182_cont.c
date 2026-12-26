// Offline reproduction/regression for profilecont.c PIN-lock & deletion pruning.
#include "perfilcont.h"
#include "progresso.h"
#include "catalogo.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *arquivo, *snapshot;
static int perfil = 1;
static long long agora = 1757000000000LL;
static ContaPerfil lista[CONTA_PERFIL_MAX];
static int nLista;

char *dados_ler(const char *nome) {
  char **f = !strcmp(nome, "perfilcont.txt") ? &snapshot : &arquivo;
  return *f ? strdup(*f) : NULL;
}
int dados_gravar(const char *nome, const char *c) {
  char **f = !strcmp(nome, "perfilcont.txt") ? &snapshot : &arquivo;
  free(*f); *f = strdup(c); return 1;
}
int dados_apagar(const char *nome) {
  char **f = !strcmp(nome, "perfilcont.txt") ? &snapshot : &arquivo;
  free(*f); *f = NULL; return 1;
}
int perfis_ativo(void) { return perfil; }
int perfis_n(void) { return nLista; }
const ContaPerfil *perfis_item(int i) { return i >= 0 && i < nLista ? &lista[i] : NULL; }
int ajustes_cw_concluido(void) { return 90; }
int ajustes_cw_minimo(void) { return 1; }
static long long relogio(void) { return agora; }

int cat_copiar_por_id(const char *id, const char *tipo, CatItem *s) {
  (void)tipo;
  memset(s, 0, sizeof *s);
  snprintf(s->imdb, sizeof s->imdb, "%s", id);
  snprintf(s->titulo, sizeof s->titulo, "Title-%s", id);
  snprintf(s->poster, sizeof s->poster, "https://posters.invalid/%s.jpg", id);
  return 1;
}

static void gravar(int p, const char *id) {
  perfil = p;
  agora += 1000;
  assert(prog_gravar_local(id, 0, 0, 1200, 3600, -1));
}

int main(void) {
  int fails = 0;
#define CHECK(cond, msg) do { \
  if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } \
  else { printf("PASS: %s\n", msg); } \
} while (0)

  prog_definir_relogio(relogio);
  perfilcont_esquecer();
  free(arquivo); arquivo = NULL;
  prog_invalidar();

  memset(lista, 0, sizeof lista);
  nLista = 3;
  lista[0].indice = 1; strcpy(lista[0].nome, "Alice");
  lista[1].indice = 2; strcpy(lista[1].nome, "Bob");
  lista[2].indice = 3; strcpy(lista[2].nome, "Carol");

  gravar(1, "tt-alice");
  gravar(2, "tt-bob");
  gravar(3, "tt-carol");
  perfilcont_registrar();
  CHECK(snapshot && strstr(snapshot, "Title-tt-alice") &&
        strstr(snapshot, "Title-tt-bob") && strstr(snapshot, "Title-tt-carol"),
        "initial snapshots saved for unlocked profiles 1, 2, 3");

  // Bob gets PIN-locked: stale disk snapshot must be pruned.
  lista[1].temPin = 1;
  perfilcont_registrar();
  CHECK(snapshot && strstr(snapshot, "Title-tt-alice") &&
        !strstr(snapshot, "Title-tt-bob") && strstr(snapshot, "Title-tt-carol"),
        "PIN-locked profile Bob pruned from perfilcont.txt");

  // Carol is deleted from profile list: stale disk snapshot must be pruned.
  nLista = 2;
  perfilcont_registrar();
  CHECK(snapshot && strstr(snapshot, "Title-tt-alice") &&
        !strstr(snapshot, "Title-tt-bob") && !strstr(snapshot, "Title-tt-carol"),
        "deleted profile Carol pruned from perfilcont.txt");

  // Unlocking Bob later should not leak old stale snapshot before refresh.
  PerfilCont c;
  lista[1].temPin = 0;
  // Clear catalog match? Already simulated; verify perfilcont_esquecer removes file.
  perfilcont_esquecer();
  CHECK(snapshot == NULL && !perfilcont_de(&(ContaPerfil){ .indice = 99 }, &c),
        "esquecer wipes perfilcont.txt");

  printf("profile182_cont: %d failure(s)\n", fails);
  return fails ? 1 : 0;
}
