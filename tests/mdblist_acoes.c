// Focused offline test for MDBList v2 tracking mutation actions:
// clearProgress (/scrobble/clear), evaluate (/sync/ratings), writeHistory (/sync/watched).
#include "mdblistacoes.h"
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fakePerfil = 1;
static unsigned fakeGer = 1;
static uint64_t fakeSess = 1;
static long fakeUid = 42;
static int fakeLigado = 1;
static int fakeNotas = 1;
static char fakeVinculo[33] = "0123456789abcdef0123456789abcdef";

int ajustes_ratings_fonte(void) { return fakeNotas ? 3 : 0; }
int mdblistauth_escopo(MbaEscopo *out) {
  if (!out || !fakeLigado) return 0;
  out->perfil = fakePerfil; out->geracao = fakeGer; out->sessao = fakeSess;
  return 1;
}
int mdblistauth_escopo_atual(const MbaEscopo *s) {
  return s && fakeLigado && s->perfil == fakePerfil &&
         s->geracao == fakeGer && s->sessao == fakeSess;
}
int mdblistauth_escopo_travar(const MbaEscopo *s, char *nome, unsigned tam) {
  if (!mdblistauth_escopo_atual(s)) return 0;
  snprintf(nome, tam, "mdblist-retrato-p%d.txt", fakePerfil);
  return 1;
}
void mdblistauth_escopo_destravar(void) {}
long mdblistauth_usuario_id_travado(void) { return fakeUid; }
const char *mdblistauth_vinculo_travado(void) { return fakeVinculo; }
void mdblistauth_arquivo(char *dst, unsigned tam, int p, const char *meio) {
  snprintf(dst, tam, "mdblist-%s-p%d.txt", meio ? meio : "cred", p);
}

static char *savedText;
static char savedName[128];
static int saveFail;
char *dados_ler(const char *nome) {
  if (savedText && !strcmp(nome, savedName)) return strdup(savedText);
  return NULL;
}
int dados_gravar(const char *nome, const char *txt) {
  if (saveFail) return 0;
  free(savedText);
  savedText = strdup(txt ? txt : "");
  snprintf(savedName, sizeof savedName, "%s", nome);
  return 1;
}

static int getCount;
static char *fakeGet(void *ctx, const char *path, const char *query,
                     char *nextCursor, int cursorTam, int *status) {
  (void)ctx; (void)query;
  if (nextCursor && cursorTam > 0) nextCursor[0] = 0;
  getCount++;
  *status = 200;
  if (!strcmp(path, "/sync/last_activities"))
    return strdup("{\"server_time\":\"2026-12-30T10:00:00Z\",\"movies\":{\"watched_at\":null,\"paused_at\":null},\"episodes\":{\"watched_at\":null,\"paused_at\":null},\"journal_at\":null}");
  if (!strcmp(path, "/sync/watched")) return strdup("{\"movies\":[],\"shows\":[]}");
  if (!strcmp(path, "/sync/playback"))
    return strdup("[{\"id\":1,\"type\":\"movie\",\"progress\":40,\"paused_at\":\"2026-12-30T09:00:00Z\",\"movie\":{\"ids\":{\"imdb\":\"tt1111111\"}}},"
                  "{\"id\":2,\"type\":\"movie\",\"progress\":55,\"paused_at\":\"2026-12-30T09:10:00Z\",\"movie\":{\"ids\":{\"imdb\":\"tt2222222\"}}}]");
  if (!strcmp(path, "/sync/ratings"))
    return strdup("{\"movies\":[{\"rating\":7,\"rated_at\":\"2026-12-30T08:00:00Z\",\"movie\":{\"ids\":{\"imdb\":\"tt1111111\"}}}]}");
  if (!strcmp(path, "/sync/dropped")) return strdup("{\"shows\":[]}");
  if (!strcmp(path, "/sync/seasons/dropped")) return strdup("{\"seasons\":[]}");
  return strdup("{}");
}
MdbSyncTransporte mdblistrede_transporte(MbaEscopo *escopo) {
  (void)escopo;
  MdbSyncTransporte t = { .pedir = fakeGet };
  return t;
}

static char lastPath[64], lastQuery[64], lastBody[16384];
static int postCalls, nextStatus = 200;
static const char *nextResp;
char *mdblistrede_postar(const MbaEscopo *escopo, const char *caminho,
                         const char *query, const char *json, int *status) {
  assert(escopo && caminho && json && status);
  postCalls++;
  snprintf(lastPath, sizeof lastPath, "%s", caminho);
  snprintf(lastQuery, sizeof lastQuery, "%s", query ? query : "");
  snprintf(lastBody, sizeof lastBody, "%s", json);
  *status = nextStatus;
  return nextResp ? strdup(nextResp) : NULL;
}

static void esperarCiclo(void) {
  for (int i = 0; i < 500 && !mdblistciclo_inicializado(); i++) {
    mdblistciclo_passo(0);
    usleep(2000);
  }
}

int main(void) {
  MdbSyncTransporte tr = { .pedir = fakeGet };
  mdblistciclo_definir_transporte(&tr);
  esperarCiclo();
  assert(mdblistciclo_inicializado());
  assert(savedText && strstr(savedText, "tt1111111") && strstr(savedText, "tt2222222"));

  MbaEscopo scope;
  assert(mdblistauth_escopo(&scope));
  MdbIds m1 = {0}; snprintf(m1.imdb, sizeof m1.imdb, "tt1111111");
  MdbIds m2 = {0}; snprintf(m2.imdb, sizeof m2.imdb, "tt2222222");

  // 1) clearProgress: invalid payload rejected, valid clears tt1111111 only, 404 accepted.
  nextStatus = 200;
  nextResp = "{\"action\":\"clear\",\"deleted\":\"yes\"}";
  assert(mdblistacoes_limpar_progresso(&scope, &m1, -1, -1) == -1);
  assert(savedText && strstr(savedText, "tt1111111"));

  nextResp = "{\"action\":\"clear\",\"deleted\":true}";
  assert(mdblistacoes_limpar_progresso(&scope, &m1, -1, -1) == 0);
  assert(!strcmp(lastPath, "/scrobble/clear") && strstr(lastBody, "\"movie\"") && strstr(lastBody, "tt1111111"));
  assert(savedText && !strstr(savedText, "p\t0\titt1111111") && strstr(savedText, "p\t0\titt2222222"));

  nextStatus = 404;
  nextResp = NULL;
  assert(mdblistacoes_limpar_progresso(&scope, &m2, -1, -1) == 0);
  assert(savedText && !strstr(savedText, "p\t0\titt2222222"));

  // 2) avaliar: movie add, ep with epIds, ep without epIds, remove, not_found bucket invalidation, HTTP 500.
  nextStatus = 200;
  nextResp = "{\"added\":{\"movies\":1}}";
  assert(mdblistacoes_avaliar(&scope, MDBT_MOVIE, &m1, -1, -1, 0, 0, 9.0, "2026-12-30T11:00:00Z") == 1);
  assert(!strcmp(lastPath, "/sync/ratings") && strstr(lastBody, "\"rating\":9.00"));
  assert(savedText && strstr(savedText, "n\t0\titt1111111\t-1\t-1\t9.0000"));

  MdbIds sh = {0}; snprintf(sh.imdb, sizeof sh.imdb, "tt7777777");
  assert(mdblistacoes_avaliar(&scope, MDBT_EPISODE, &sh, 1, 2, 555, 0, 8.5, NULL) == 1);
  assert(strstr(lastBody, "\"episodes\"") && strstr(lastBody, "\"tmdb\":555"));
  assert(mdblistacoes_avaliar(&scope, MDBT_EPISODE, &sh, 1, 3, 0, 0, 7.5, NULL) == 1);
  assert(strstr(lastBody, "\"shows\"") && strstr(lastBody, "\"seasons\"") && strstr(lastBody, "\"number\":3"));
  assert(mdblistacoes_avaliar(&scope, MDBT_MOVIE, &m1, -1, -1, 0, 0, 0.0, NULL) == 1);
  assert(!strcmp(lastPath, "/sync/ratings/remove"));

  nextResp = "{\"not_found\":{\"movies\":[{\"ids\":{\"imdb\":\"tt1111111\"}}]},\"errors\":[]}";
  assert(mdblistacoes_avaliar(&scope, MDBT_MOVIE, &m1, -1, -1, 0, 0, 6.0, NULL) == 0);
  // Ratings bucket invalidated => next mdblistciclo_passo triggers a refresh even within TTL.
  int gBefore = getCount;
  mdblistciclo_passo(0);
  for (int i = 0; i < 500 && getCount == gBefore; i++) usleep(2000);
  assert(getCount > gBefore);
  for (int i = 0; i < 500 && !mdblistciclo_inicializado(); i++) usleep(2000);

  nextStatus = 500;
  nextResp = NULL;
  assert(mdblistacoes_avaliar(&scope, MDBT_MOVIE, &m1, -1, -1, 0, 0, 6.0, NULL) == -1);

  // 3) historico: disjoint receipt accepted, playback cleared, partial remove returns -2, 101-item batching.
  MdbAlvo a1 = {0};
  a1.ids = m1;
  a1.season = -1; a1.episode = -1;
  a1.watchedAtMs = 1798624800000LL;
  nextStatus = 200;
  nextResp = "{\"updated\":{\"movies\":1},\"not_found\":{},\"errors\":[],\"plays\":[{\"type\":\"movie\",\"ids\":{\"mdblist\":\"mv_1\"},\"watched_at\":\"2026-12-30T10:00:00Z\"}]}";
  assert(mdblistacoes_historico(&scope, &a1, 1, 0, 1798624800000LL) == 0);
  assert(!strcmp(lastPath, "/sync/watched") && !strcmp(lastQuery, "report_added=true"));
  assert(savedText && strstr(savedText, "a\t0\titt1111111"));

  // Invalid receipt returns -1.
  nextResp = "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"imdb\":\"tt9999999\"},\"watched_at\":\"2026-12-30T10:00:00Z\"}]}";
  assert(mdblistacoes_historico(&scope, &a1, 1, 0, 1798624800000LL) == -1);

  // Partial remove returns -2.
  nextResp = "{\"deleted\":{\"movies\":0},\"not_found\":{\"movies\":1},\"errors\":[]}";
  assert(mdblistacoes_historico(&scope, &a1, 1, 1, 1798624800000LL) == -2);
  assert(!strcmp(lastPath, "/sync/watched/remove") && !lastQuery[0]);

  // Complete remove clears watched row.
  nextResp = "{\"deleted\":{\"movies\":1},\"not_found\":{},\"errors\":[]}";
  assert(mdblistacoes_historico(&scope, &a1, 1, 1, 1798624800000LL) == 0);
  assert(savedText && !strstr(savedText, "a\t0\titt1111111"));

  // Chunking: 101 items => 2 POSTs (100 + 1).
  MdbAlvo lote[101];
  memset(lote, 0, sizeof lote);
  for (int i = 0; i < 101; i++) {
    snprintf(lote[i].ids.imdb, sizeof lote[i].ids.imdb, "tt%07d", 3000000 + i);
    lote[i].season = -1; lote[i].episode = -1;
  }
  postCalls = 0;
  nextResp = "{\"deleted\":{\"movies\":100},\"not_found\":{},\"errors\":[]}";
  assert(mdblistacoes_historico(&scope, lote, 101, 1, 1798624800000LL) == 0);
  assert(postCalls == 2);

  free(savedText);
  puts("PASS T135/T136/D09/S055/S059 MDBList tracking actions (clearProgress/evaluate/writeHistory)");
  return 0;
}
