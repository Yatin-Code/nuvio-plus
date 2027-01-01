// Focused offline test for MDBList v2 scrobble (T135, T136, S256).
// Links real mdblistscrobble.c, mdblistciclo.c, mdblistsync.c, mdbtrack.c,
// mdbrecibo.c, idirmaos.c, js.c, jsw.c against fake auth/disk/HTTP.
#include "mdblistscrobble.h"
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include "mdbmapea.h"
#include "traktscrobble.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Fake single-profile/account state so we can test stale-scope rejection too.
static int fakePerfil = 1;
static unsigned fakeGer = 1;
static uint64_t fakeSess = 1;
static long fakeUid = 42;
static int fakeLigado = 1;
static char fakeVinculo[33] = "0123456789abcdef0123456789abcdef";
static int fakeThreshold = 90;

int ajustes_ratings_fonte(void) { return 0; }
int ajustes_mdblist_threshold(void) { return fakeThreshold; }

// ---- numeracao do MDBList injetada (mdbmapea) ------------------------------
// Padrao: MESMOS numeros (os cenarios de cima mantem as coordenadas). O show
// tt999123 ve T1+T2 no add-on e T1 so no TMDB: o fio manda S1E13, nao S2E5.
static char *metaMapea(const char *showId) {
  if (showId && !strcmp(showId, "tt999123")) {
    char *corpo = (char *)malloc(2048);
    int i;
    size_t n = 0;
    strcpy(corpo, "{\"videos\":[");
    n = strlen(corpo);
    for (i = 1; i <= 13; i++)
      n += (size_t)snprintf(corpo + n, 96, "%s{\"id\":\"v%d\",\"season\":%d,\"episode\":%d,"
                            "\"released\":\"2013-04-14\"}",
                            i > 1 ? "," : "", i, i <= 8 ? 1 : 2, i <= 8 ? i : i - 8);
    strcat(corpo + n, "]}");
    return corpo;
  }
  return strdup("{\"videos\":[{\"id\":\"x1\",\"season\":1,\"episode\":1,"
                "\"released\":\"2013-04-14\"}]}");
}
static char *buscaMapea(const char *url, int *status) {
  if (status) *status = 200;
  if (strstr(url, "/find/")) return strdup("{\"tv_results\":[{\"id\":42}]}");
  if (strstr(url, "/season/")) {
    char *corpo = (char *)malloc(1024);
    int i;
    size_t n = 0;
    strcpy(corpo, "{\"episodes\":[");
    n = strlen(corpo);
    for (i = 1; i <= 13; i++)
      n += (size_t)snprintf(corpo + n, 64, "%s{\"episode_number\":%d,\"name\":\"N%d\"}",
                            i > 1 ? "," : "", i, i);
    strcat(corpo + n, "]}");
    return corpo;
  }
  if (strstr(url, "/tv/42"))
    return strdup("{\"seasons\":[{\"season_number\":1,\"episode_count\":13}]}");
  return strdup("{\"seasons\":[{\"season_number\":1,\"episode_count\":1}]}");
}
static const char *chaveMapea(void) { return "chave-de-teste"; }

int mdblistauth_escopo(MbaEscopo *out) {
  if (!out || !fakeLigado) return 0;
  out->perfil = fakePerfil;
  out->geracao = fakeGer;
  out->sessao = fakeSess;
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

// In-memory disk.
static char *savedText;
static char savedName[128];
char *dados_ler(const char *nome) {
  if (savedText && !strcmp(nome, savedName)) return strdup(savedText);
  return NULL;
}
int dados_gravar(const char *nome, const char *txt) {
  free(savedText);
  savedText = strdup(txt ? txt : "");
  snprintf(savedName, sizeof savedName, "%s", nome);
  return 1;
}

// Fake transport for mdblistciclo initial load.
static char *fakeGet(void *ctx, const char *path, const char *query,
                     char *nextCursor, int cursorTam, int *status) {
  (void)ctx; (void)query; (void)nextCursor; (void)cursorTam;
  if (nextCursor && cursorTam > 0) nextCursor[0] = 0;
  *status = 200;
  if (!strcmp(path, "/sync/last_activities"))
    return strdup("{\"server_time\":\"2026-12-30T10:00:00Z\",\"movies\":{\"watched_at\":null,\"paused_at\":null},\"episodes\":{\"watched_at\":null,\"paused_at\":null},\"journal_at\":null}");
  if (!strcmp(path, "/sync/watched")) return strdup("{\"movies\":[],\"shows\":[]}");
  if (!strcmp(path, "/sync/playback")) return strdup("[]");
  if (!strcmp(path, "/sync/dropped")) return strdup("{\"shows\":[]}");
  if (!strcmp(path, "/sync/seasons/dropped")) return strdup("{\"seasons\":[]}");
  return strdup("{}");
}

MdbSyncTransporte mdblistrede_transporte(MbaEscopo *escopo) {
  (void)escopo;
  MdbSyncTransporte t = { .pedir = fakeGet };
  return t;
}

// Fake mdblistrede_postar capturing path, query, body.
static char lastPath[64], lastQuery[64], lastBody[512];
static int nextStatus = 200;
static const char *nextResp = NULL;
static int switchBeforeReturn;
static int postCalls;

char *mdblistrede_postar(const MbaEscopo *escopo, const char *caminho,
                         const char *query, const char *json, int *status) {
  assert(escopo && caminho && json && status);
  postCalls++;
  snprintf(lastPath, sizeof lastPath, "%s", caminho);
  snprintf(lastQuery, sizeof lastQuery, "%s", query ? query : "");
  snprintf(lastBody, sizeof lastBody, "%s", json);
  if (switchBeforeReturn) {
    fakePerfil = 2;
    fakeGer = 2;
    fakeUid = 99;
    switchBeforeReturn = 0;
  }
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
  mdbmapea_definir_fontes(metaMapea, buscaMapea);
  mdbmapea_definir_chave(chaveMapea);
  // 1) Body formatting: floor to 2 decimals, clamp 0..100, app_name/app_version.
  char body[512];
  MdbScrAlvo movie = { .tipo = MDBT_MOVIE, .season = -1, .episode = -1,
                       .progressPercent = 84.999, .contentEndPercent = NAN };
  snprintf(movie.ids.imdb, sizeof movie.ids.imdb, "tt1234567");
  assert(mdblistscrobble_corpo(&movie, "1.8.2", body, sizeof body));
  assert(strstr(body, "\"movie\"") && strstr(body, "\"imdb\":\"tt1234567\""));
  assert(strstr(body, "\"progress\":84.99"));
  assert(strstr(body, "\"app_name\":\"NuvioTV\"") && strstr(body, "\"app_version\":\"1.8.2\""));

  movie.progressPercent = 150.0;
  assert(mdblistscrobble_corpo(&movie, NULL, body, sizeof body));
  assert(strstr(body, "\"progress\":100.00") && strstr(body, "\"app_version\":\"dev\""));

  movie.progressPercent = NAN;
  assert(!mdblistscrobble_corpo(&movie, NULL, body, sizeof body));
  movie.progressPercent = 50.0;

  MdbScrAlvo ep = { .tipo = MDBT_EPISODE, .season = 2, .episode = 5,
                    .progressPercent = 42.349, .contentEndPercent = 85.7 };
  snprintf(ep.ids.imdb, sizeof ep.ids.imdb, "tt7654321");
  ep.ids.tmdb = 1396;
  assert(mdblistscrobble_corpo(&ep, "1.8.2", body, sizeof body));
  assert(strstr(body, "\"show\"") && strstr(body, "\"season\":2") && strstr(body, "\"episode\":5"));
  assert(strstr(body, "\"progress\":42.34"));

  // 2) Receipt validation unit cases.
  MdbScrResultado res;
  // Stop 409 => already recorded scrobble (watched = 1).
  assert(mdblistscrobble_validar_recibo(NULL, 409, MDBSCR_STOP, &movie, 90, 1000, &res) == 0);
  assert(res.watched == 1 && res.skip == 0 && res.progress == 50.0 && res.updatedAtMs == 1000);
  // Pause 409 => rejected!
  assert(mdblistscrobble_validar_recibo(NULL, 409, MDBSCR_PAUSE, &movie, 90, 1000, &res) == -1);
  // Skip => no mutation.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"skip\",\"progress\":95}", 200, MDBSCR_STOP, &movie, 90, 1000, &res) == 0);
  assert(res.skip == 1 && res.watched == 0);
  // Invalid action for start.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"pause\",\"progress\":10}", 200, MDBSCR_START, &movie, 90, 1000, &res) == -1);
  // Out-of-range progress.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"pause\",\"progress\":101}", 200, MDBSCR_PAUSE, &movie, 90, 1000, &res) == -1);
  // Mismatched parent IDs.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"pause\",\"progress\":10,\"movie\":{\"ids\":{\"imdb\":\"tt9999999\"}}}", 200, MDBSCR_PAUSE, &movie, 90, 1000, &res) == -1);
  // Mismatched episode coordinate.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"pause\",\"progress\":10,\"episode\":{\"season\":2,\"number\":6}}", 200, MDBSCR_PAUSE, &ep, 85, 1000, &res) == -1);
  // Valid episode receipt with strict timestamp.
  assert(mdblistscrobble_validar_recibo("{\"action\":\"stop\",\"progress\":85,\"watched_at\":\"2026-12-30T12:00:00Z\",\"show\":{\"ids\":{\"imdb\":\"tt7654321\",\"tvdb\":81189}},\"episode\":{\"season\":2,\"number\":5}}", 200, MDBSCR_STOP, &ep, 85, 1000, &res) == 0);
  assert(res.watched == 1 && res.skip == 0 && res.mergedIds.tvdb == 81189 && res.updatedAtMs > 1000);

  // 3) Live cycle + scoped POST + min_progress + snapshot update/invalidation.
  MdbSyncTransporte tr = { .pedir = fakeGet };
  mdblistciclo_definir_transporte(&tr);
  esperarCiclo();
  assert(mdblistciclo_inicializado());

  MbaEscopo scope;
  assert(mdblistauth_escopo(&scope));

  // Pause episode with user threshold 90 and credits marker 85.7 => min_progress=85.
  fakeThreshold = 90;
  ep.progressPercent = 40.0;
  ep.contentEndPercent = 85.7;
  nextStatus = 200;
  nextResp = "{\"action\":\"pause\",\"progress\":40,\"paused_at\":\"2026-12-30T12:01:00Z\",\"show\":{\"ids\":{\"imdb\":\"tt7654321\"}}}";
  assert(mdblistscrobble_enviar(&scope, MDBSCR_PAUSE, &ep, 90.0, 2000, &res) == 0);
  assert(!strcmp(lastPath, "/v2/scrobble/pause") && !strcmp(lastQuery, "min_progress=85"));
  assert(strstr(lastBody, "\"app_version\":\"1.8.2\""));
  assert(mdblistciclo_inicializado());
  assert(savedText && strstr(savedText, "p\t") && strstr(savedText, "tt7654321"));

  // Stop episode at 86% with min_progress=85 => moves playback to watched!
  ep.progressPercent = 86.0;
  nextResp = "{\"action\":\"stop\",\"progress\":86,\"watched_at\":\"2026-12-30T12:05:00Z\",\"show\":{\"ids\":{\"imdb\":\"tt7654321\"}}}";
  assert(mdblistscrobble_enviar(&scope, MDBSCR_STOP, &ep, 90.0, 3000, &res) == 0);
  assert(res.watched == 1);
  assert(!strcmp(lastPath, "/v2/scrobble/stop") && !strcmp(lastQuery, "min_progress=85"));
  assert(savedText && strstr(savedText, "a\t") && !strstr(savedText, "p\t"));

  // Stop 409 => still watched, NOT invalidated.
  movie.progressPercent = 92.0;
  nextStatus = 409;
  nextResp = NULL;
  assert(mdblistscrobble_enviar(&scope, MDBSCR_STOP, &movie, 90.0, 4000, &res) == 0);
  assert(res.watched == 1 && mdblistciclo_inicializado());

  // 500 error => invalidates snapshot.
  nextStatus = 500;
  nextResp = "{\"error\":\"boom\"}";
  assert(mdblistscrobble_enviar(&scope, MDBSCR_PAUSE, &movie, 90.0, 5000, &res) == -1);
  assert(!mdblistciclo_inicializado());

  // Re-initialize and verify in-flight profile switch never overwrites new profile snapshot.
  mdblistciclo_passo(0);
  esperarCiclo();
  assert(mdblistciclo_inicializado());
  char *beforeSwitch = strdup(savedText);
  switchBeforeReturn = 1;
  nextStatus = 200;
  nextResp = "{\"action\":\"scrobble\",\"progress\":95,\"movie\":{\"ids\":{\"imdb\":\"tt1234567\"}}}";
  assert(mdblistscrobble_enviar(&scope, MDBSCR_STOP, &movie, 90.0, 6000, &res) == 0);
  assert(savedText && !strcmp(savedText, beforeSwitch));
  free(beforeSwitch);

  // Restore profile 1 and test non-blocking event dedupe + strict episode ID parse.
  fakePerfil = 1; fakeGer = 3; fakeUid = 42;
  nextStatus = 200;
  nextResp = "{\"action\":\"start\",\"progress\":10,\"movie\":{\"ids\":{\"imdb\":\"tt1234567\"}}}";
  postCalls = 0;
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567:1:2junk", 10, 100, NAN) == 0);
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "ttabc", 10, 100, NAN) == 0);
  assert(mdblistscrobble_evento(SCR_EV_PAUSOU, "tt1234567", 10, 100, NAN) == 0); // no active session
  assert(mdblistscrobble_evento(SCR_EV_SAIU, "tt1234567", 10, 100, NAN) == 0);   // no active session
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567", 10, 100, NAN) == 1);
  assert(mdblistscrobble_evento(SCR_EV_PONTO, "tt1234567", 11, 100, NAN) == 0);   // ignored, keeps START active
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567", 12, 100, NAN) == 0); // deduped START
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 1);

  // Pause then resume allows a fresh START; stop closes session.
  postCalls = 0;
  nextResp = "{\"action\":\"pause\",\"progress\":15,\"movie\":{\"ids\":{\"imdb\":\"tt1234567\"}}}";
  assert(mdblistscrobble_evento(SCR_EV_PAUSOU, "tt1234567", 15, 100, NAN) == 1);
  assert(mdblistscrobble_evento(SCR_EV_PAUSOU, "tt9999999", 15, 100, NAN) == 0); // wrong title
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 1 && !strcmp(lastPath, "/v2/scrobble/pause"));

  // 3 consecutive failures on the same session open the circuit breaker until stop or title change.
  postCalls = 0;
  nextStatus = 500;
  nextResp = "{\"error\":\"fail\"}";
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567", 20, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_evento(SCR_EV_PAUSOU, "tt1234567", 21, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567", 22, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(postCalls == 3);
  assert(mdblistscrobble_evento(SCR_EV_PAUSOU, "tt1234567", 23, 100, NAN) == 0);
  assert(mdblistscrobble_evento(SCR_EV_SAIU, "tt1234567", 24, 100, NAN) == 0); // breaker suppresses stop and resets
  assert(postCalls == 3);
  // After stop reset, a fresh START is allowed again.
  nextStatus = 200;
  nextResp = "{\"action\":\"start\",\"progress\":25,\"movie\":{\"ids\":{\"imdb\":\"tt1234567\"}}}";
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt1234567", 25, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 4);

  postCalls = 0;
  nextStatus = 200;
  nextResp = "{\"action\":\"start\",\"progress\":10,\"movie\":{\"ids\":{\"tmdb\":42}}}";
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tmdb:m42", 10, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 1 && strstr(lastBody, "\"tmdb\":42"));
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tmdb:t42:2:5junk", 10, 100, NAN) == 0);
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tmdb:t42:999999999999999999999999:5", 10, 100, NAN) == 0);
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tmdb:m999999999999999999999999999", 10, 100, NAN) == 0);
  postCalls = 0;
  nextResp = "{\"action\":\"start\",\"progress\":10,\"show\":{\"ids\":{\"tmdb\":42}},\"episode\":{\"season\":2,\"number\":5}}";
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tmdb:t42:2:5", 10, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 1 && strstr(lastBody, "\"season\":2") && strstr(lastBody, "\"episode\":5"));

  // 4) Worker mapping: the player speaks the add-on numbering, MDBList reads
  //    the TMDB's — the queued START travels as S1E13, not S2E5.
  postCalls = 0;
  nextStatus = 200;
  nextResp = "{\"action\":\"start\",\"progress\":10,\"show\":{\"ids\":{\"imdb\":\"tt999123\"}},\"episode\":{\"season\":1,\"number\":13}}";
  assert(mdblistscrobble_evento(SCR_EV_TOCANDO, "tt999123:2:5", 10, 100, NAN) == 1);
  for (int i = 0; i < 500 && !mdblistscrobble_ocioso(); i++) usleep(2000);
  assert(mdblistscrobble_ocioso() && postCalls == 1);
  assert(strstr(lastBody, "\"season\":1") && strstr(lastBody, "\"episode\":13"));
  mdbmapea_limpar();

  free(savedText);
  puts("PASS T135/T136/S256 MDBList v2 scrobble, threshold, receipt validation and scoped snapshot");
  return 0;
}
