// Grupos de aliases irmaos. Ver idirmaos.h.
//
// E um cache re-obtivel, como o da agenda: tetos fixos, aliases guardados
// em minusculas, e a fusao transitiva do oficial (linhas que dividem um
// alias fundos num grupo so). Nao escreve em disco: nasce dos parsers do
// Simkl/MDBList a cada arranque, e perder o grupo so custa o colapso ate
// o proximo parser rodar.
#include "idirmaos.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IDIRMAOS_FONTES_MAX 16
#define IDIRMAOS_GRUPOS_MAX 128
#define IDIRMAOS_MEMBROS_MAX 32
#define IDIRMAOS_OPTOUT_MAX 256

typedef struct {
  char fonte[IDIRMAOS_FONTES_MAX];
  char membros[IDIRMAOS_MEMBROS_MAX][IDIRMAOS_ALIAS_MAX];
  int n;
} IdGrupo;

static IdGrupo grupos[IDIRMAOS_GRUPOS_MAX];
static int nGrupos;
static struct { char fonte[IDIRMAOS_FONTES_MAX]; char alias[IDIRMAOS_ALIAS_MAX]; } optouts[IDIRMAOS_OPTOUT_MAX];
static int nOptouts;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;

static void copiaMinuscula(char *dst, size_t tam, const char *src) {
  size_t i;
  if (!src) src = "";
  for (i = 0; src[i] && i + 1 < tam; i++) dst[i] = (char)tolower((unsigned char)src[i]);
  dst[i] = 0;
}

static int grupoContem(const IdGrupo *g, const char *alias) {
  int i;
  for (i = 0; i < g->n; i++) if (!strcmp(g->membros[i], alias)) return 1;
  return 0;
}

static void grupoSome(IdGrupo *g, const char *alias) {
  if (grupoContem(g, alias) || g->n >= IDIRMAOS_MEMBROS_MAX) return;
  copiaMinuscula(g->membros[g->n++], IDIRMAOS_ALIAS_MAX, alias);
}

// A ordem de insercao nao importa para quem chama (a consulta ordena).
void idirmaos_adicionar(const char *fonte, const char *const *aliases, int n) {
  char f[IDIRMAOS_FONTES_MAX];
  char unicos[IDIRMAOS_MEMBROS_MAX][IDIRMAOS_ALIAS_MAX];
  int nu = 0, i, j, absorver[IDIRMAOS_GRUPOS_MAX], na = 0;
  IdGrupo novo;
  if (!aliases || n < 2) return;
  copiaMinuscula(f, sizeof f, fonte && fonte[0] ? fonte : "geral");
  for (i = 0; i < n && nu < IDIRMAOS_MEMBROS_MAX; i++) {
    char a[IDIRMAOS_ALIAS_MAX];
    int dup = 0;
    copiaMinuscula(a, sizeof a, aliases[i]);
    if (!a[0]) continue;
    for (j = 0; j < nu; j++) if (!strcmp(unicos[j], a)) dup = 1;
    if (!dup) copiaMinuscula(unicos[nu++], IDIRMAOS_ALIAS_MAX, a);
  }
  if (nu < 2) return;
  memset(&novo, 0, sizeof novo);
  copiaMinuscula(novo.fonte, sizeof novo.fonte, f);
  pthread_mutex_lock(&trava);
  for (i = 0; i < nGrupos; i++) {
    if (strcmp(grupos[i].fonte, f)) continue;
    for (j = 0; j < nu; j++)
      if (grupoContem(&grupos[i], unicos[j])) { absorver[na++] = i; break; }
  }
  for (i = 0; i < na; i++)
    for (j = 0; j < grupos[absorver[i]].n; j++) grupoSome(&novo, grupos[absorver[i]].membros[j]);
  for (i = 0; i < nu; i++) grupoSome(&novo, unicos[i]);
  for (i = na - 1; i >= 0; i--) grupos[absorver[i]] = grupos[--nGrupos];
  if (nGrupos < IDIRMAOS_GRUPOS_MAX) grupos[nGrupos++] = novo;
  pthread_mutex_unlock(&trava);
}

static int cmpAlias(const void *a, const void *b) {
  return strcmp((const char *)a, (const char *)b);
}

int idirmaos_irmaos(const char *fonte, const char *alias,
                    char out[][IDIRMAOS_ALIAS_MAX], int max) {
  char f[IDIRMAOS_FONTES_MAX], a[IDIRMAOS_ALIAS_MAX];
  char achados[IDIRMAOS_MEMBROS_MAX][IDIRMAOS_ALIAS_MAX];
  int na = 0, i, j, total = 0;
  if (!alias || !alias[0] || !out || max <= 0) return 0;
  copiaMinuscula(f, sizeof f, fonte && fonte[0] ? fonte : "geral");
  copiaMinuscula(a, sizeof a, alias);
  pthread_mutex_lock(&trava);
  for (i = 0; i < nGrupos; i++) {
    if (strcmp(grupos[i].fonte, f) || !grupoContem(&grupos[i], a)) continue;
    for (j = 0; j < grupos[i].n; j++) {
      int dup = 0, k;
      if (!strcmp(grupos[i].membros[j], a)) continue;
      for (k = 0; k < na; k++) if (!strcmp(achados[k], grupos[i].membros[j])) dup = 1;
      if (!dup && na < IDIRMAOS_MEMBROS_MAX)
        copiaMinuscula(achados[na++], IDIRMAOS_ALIAS_MAX, grupos[i].membros[j]);
    }
  }
  pthread_mutex_unlock(&trava);
  qsort(achados, (size_t)na, IDIRMAOS_ALIAS_MAX, cmpAlias);
  total = na < max ? na : max;
  for (i = 0; i < total; i++) copiaMinuscula(out[i], IDIRMAOS_ALIAS_MAX, achados[i]);
  return total;
}

void idirmaos_optout_adicionar(const char *fonte, const char *const *aliases, int n) {
  char f[IDIRMAOS_FONTES_MAX];
  int i;
  if (!aliases || n <= 0) return;
  copiaMinuscula(f, sizeof f, fonte && fonte[0] ? fonte : "geral");
  pthread_mutex_lock(&trava);
  for (i = 0; i < n && nOptouts < IDIRMAOS_OPTOUT_MAX; i++) {
    char a[IDIRMAOS_ALIAS_MAX];
    int j, dup = 0;
    copiaMinuscula(a, sizeof a, aliases[i]);
    if (!a[0]) continue;
    for (j = 0; j < nOptouts; j++)
      if (!strcmp(optouts[j].fonte, f) && !strcmp(optouts[j].alias, a)) dup = 1;
    if (dup) continue;
    copiaMinuscula(optouts[nOptouts].fonte, IDIRMAOS_FONTES_MAX, f);
    copiaMinuscula(optouts[nOptouts].alias, IDIRMAOS_ALIAS_MAX, a);
    nOptouts++;
  }
  pthread_mutex_unlock(&trava);
}

int idirmaos_optout(const char *fonte, const char *alias) {
  char f[IDIRMAOS_FONTES_MAX], a[IDIRMAOS_ALIAS_MAX];
  int i, achou = 0;
  if (!alias || !alias[0]) return 0;
  copiaMinuscula(f, sizeof f, fonte && fonte[0] ? fonte : "geral");
  copiaMinuscula(a, sizeof a, alias);
  pthread_mutex_lock(&trava);
  for (i = 0; i < nOptouts; i++)
    if (!strcmp(optouts[i].fonte, f) && !strcmp(optouts[i].alias, a)) achou = 1;
  pthread_mutex_unlock(&trava);
  return achou;
}

void idirmaos_limpar(const char *fonte) {
  char f[IDIRMAOS_FONTES_MAX];
  int i, tudo = !fonte || !fonte[0];
  if (!tudo) copiaMinuscula(f, sizeof f, fonte);
  pthread_mutex_lock(&trava);
  for (i = nGrupos - 1; i >= 0; i--)
    if (tudo || !strcmp(grupos[i].fonte, f)) grupos[i] = grupos[--nGrupos];
  for (i = nOptouts - 1; i >= 0; i--)
    if (tudo || !strcmp(optouts[i].fonte, f)) optouts[i] = optouts[--nOptouts];
  pthread_mutex_unlock(&trava);
}
