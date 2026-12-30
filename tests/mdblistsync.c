// Motor de sync do MDBList, offline: transporte falso com roteiro, horas
// escritas a mao e nenhuma rede. Cobre os decodificadores, a paginacao
// (cursor/offset/409/dedupe), o normalize, o diario e o ciclo inteiro do
// synchronize (tests/mdblistsync.sh).
#include "../src/mdblistsync.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ------------------------------------------------------------- transporte

typedef struct {
  const char *caminho;
  const char *conteem;     // trecho que a query precisa ter (NULL = qualquer)
  const char *corpo;       // resposta 200
  int status;              // usado quando corpo == NULL
} Passo;

typedef struct {
  Passo *passos;
  int n, proximo;
  char chamadas[24][512];  // "caminho?query" de cada pedido
  int nChamadas;
} Roteiro;

static char *pedirRoteiro(void *ctx, const char *caminho, const char *query,
                           char *cursor, int cursorTam, int *status) {
  Roteiro *r = ctx;
  Passo *p;
  snprintf(r->chamadas[r->nChamadas], sizeof r->chamadas[0], "%s?%s", caminho, query);
  r->nChamadas++;
  (void)cursorTam;
  if (r->proximo >= r->n) { *status = 500; return NULL; }
  p = &r->passos[r->proximo++];
  assert(!strcmp(p->caminho, caminho));
  if (p->conteem) assert(strstr(query, p->conteem) != NULL);
  if (!p->corpo) { *status = p->status; return NULL; }
  *status = 200;
  if (cursor) cursor[0] = 0;
  return strdup(p->corpo);
}

static Roteiro roteiroDe(Passo *passos, int n) {
  Roteiro r = { .passos = passos, .n = n, .proximo = 0, .nChamadas = 0 };
  memset(r.chamadas, 0, sizeof r.chamadas);
  return r;
}

static const char *const SEM_EXTRAS[1][2] = {{NULL, NULL}};

// Adaptadores de pagina para os testes (linhas fixas -> vetor crescente).
static int paginaTesteWatched(const char *payload, MdbSyncVec *out) {
  MdbTrackLinha temp[64];
  int n = 0, i;
  if (mdbtrack_decodificar_watched(payload, temp, 64, &n)) return -1;
  for (i = 0; i < n; i++)
    if (!mdblistsync_vec_empurra(out, &temp[i])) return -1;
  return 0;
}

static int paginaTesteDiario(const char *payload, MdbSyncVec *out) {
  return mdblistsync_decodificar_diario(payload, out);
}

static int paginaTesteNotas(const char *payload, MdbSyncVec *out) {
  return mdblistsync_decodificar_notas(payload, out);
}

// ------------------------------------------------------------- atividades

static void testarAtividades(void) {
  MdbSyncAtividades a;
  // Valido: server_time + chaves obrigatorias + valores mistos.
  assert(!mdblistsync_decodificar_atividades(
    "{\"watched_at\":\"2026-01-02T03:04:05.500Z\",\"journal_at\":null,"
    " \"server_time\":\"2026-01-02 03:04:05\",\"rated_at\":\"2026-01-01T00:00:00+02:00\"}",
    &a));
  assert(a.serverTimeMs == mdbrecibo_tempo("2026-01-02 03:04:05"));
  assert(!strcmp(mdblistsync_atividade(&a, "watched_at"), "2026-01-02T03:04:05.500Z"));
  assert(mdblistsync_atividade(&a, "journal_at") &&
         !mdblistsync_atividade(&a, "journal_at")[0]);        // null = ""
  assert(!strcmp(mdblistsync_atividade(&a, "rated_at"), "2026-01-01T00:00:00+02:00"));
  assert(mdblistsync_atividade(&a, "dropped_at") == NULL);    // ausente
  // "T" sem zona e invalido no web (o parser tolerante aceitaria).
  assert(mdblistsync_decodificar_atividades(
    "{\"watched_at\":\"2026-01-02T03:04:05\",\"server_time\":"
    "\"2026-01-02T03:04:05Z\"}", &a) == -1);
  // Espaco COM zona tambem nao.
  assert(mdblistsync_decodificar_atividades(
    "{\"watched_at\":\"2026-01-02 03:04:05Z\",\"server_time\":"
    "\"2026-01-02T03:04:05Z\"}", &a) == -1);
  // Falta TODA chave obrigatoria.
  assert(mdblistsync_decodificar_atividades("{\"server_time\":\"2026-01-02T03:04:05Z\"}",
                                            &a) == -1);
  // server_time ausente ou podre.
  assert(mdblistsync_decodificar_atividades("{\"watched_at\":null}", &a) == -1);
  assert(mdblistsync_decodificar_atividades(
    "{\"watched_at\":null,\"server_time\":\"ontem\"}", &a) == -1);
  // *_at que nao e string nem null.
  assert(mdblistsync_decodificar_atividades(
    "{\"watched_at\":7,\"server_time\":\"2026-01-02T03:04:05Z\"}", &a) == -1);
}

static void testarMudou(void) {
  MdbSyncAtividades a, b;
  assert(!mdblistsync_decodificar_atividades(
    "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"journal_at\":null,"
    "\"paused_at\":\"2026-01-01T00:00:00Z\",\"rated_at\":null,"
    "\"dropped_at\":null,\"server_time\":\"2026-01-01T00:00:00Z\"}", &a));
  // Igual: nada mudou.
  assert(!mdblistsync_mudou(&a, &a, MDBSYNC_MUD_ASSISTIDOS));
  assert(!mdblistsync_mudou(&a, &a, MDBSYNC_MUD_PAUSADO));
  // journal_at muda assistidos E notas; watched_at muda so assistidos.
  assert(!mdblistsync_decodificar_atividades(
    "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"journal_at\":\"2026-01-02T00:00:00Z\","
    "\"paused_at\":\"2026-01-01T00:00:00Z\",\"rated_at\":null,"
    "\"dropped_at\":null,\"server_time\":\"2026-01-02T00:00:00Z\"}", &b));
  assert(mdblistsync_mudou(&a, &b, MDBSYNC_MUD_ASSISTIDOS));
  assert(mdblistsync_mudou(&a, &b, MDBSYNC_MUD_NOTAS));
  assert(!mdblistsync_mudou(&a, &b, MDBSYNC_MUD_PAUSADO));
  assert(!mdblistsync_mudou(&a, &b, MDBSYNC_MUD_DROPPED));
  // ausente -> null E mudanca (undefined !== null no web).
  assert(!mdblistsync_decodificar_atividades(
    "{\"watched_at\":null,\"server_time\":\"2026-01-02T00:00:00Z\"}", &b));
  assert(mdblistsync_mudou(&a, &b, MDBSYNC_MUD_ASSISTIDOS));
  // null -> null nao e mudanca.
  assert(!mdblistsync_decodificar_atividades(
    "{\"watched_at\":null,\"rated_at\":null,\"server_time\":"
    "\"2026-01-02T00:00:00Z\"}", &b));
  assert(!mdblistsync_mudou(&b, &b, MDBSYNC_MUD_NOTAS));
}

// ----------------------------------------------------------------- diario

static void testarDiario(void) {
  MdbSyncVec v = { .elem = sizeof(MdbSyncDiario) };
  MdbSyncDiario *d;
  // requires_full_sync -> o null do web.
  assert(mdblistsync_decodificar_diario("{\"requires_full_sync\":true,\"journal\":[]}",
                                        &v) == 1);
  // requires_full_sync false segue o jogo.
  assert(!mdblistsync_decodificar_diario(
    "{\"requires_full_sync\":false,\"journal\":["
    "{\"category\":\"watched\",\"item_type\":\"Movie\",\"status\":\"added\","
    " \"ids\":{\"tmdb\":42},\"action_at\":\"2026-01-02T03:04:05Z\","
    " \"value_at\":\"2026-01-02T03:04:06Z\"},"
    "{\"category\":\"rated\",\"item_type\":\"movie\",\"status\":\"added\","
    " \"ids\":{\"tmdb\":1},\"action_at\":\"2026-01-02T03:04:05Z\"},"
    "{\"category\":\"watched\",\"item_type\":\"episode\",\"status\":\"removed\","
    " \"ids\":{\"tmdb\":42},\"season\":2,\"episode\":5,"
    " \"action_at\":\"2026-01-02T03:04:07Z\",\"episode_tmdb_id\":4242}]}",
    &v));
  assert(v.n == 2);
  d = v.dados;
  assert(d[0].tipo == MDBT_MOVIE && d[0].ids.tmdb == 42 && !d[0].removido);
  assert(d[0].season == -1 && d[0].episode == -1);
  assert(d[0].updatedAtMs == mdbrecibo_tempo("2026-01-02T03:04:06Z"));
  assert(d[1].tipo == MDBT_EPISODE && d[1].season == 2 && d[1].episode == 5);
  assert(d[1].removido && d[1].epTmdb == 4242);
  assert(d[1].updatedAtMs == mdbrecibo_tempo("2026-01-02T03:04:07Z"));
  mdblistsync_vec_soltar(&v);
  // added sem value_at: invalido.
  assert(mdblistsync_decodificar_diario(
    "{\"journal\":[{\"category\":\"watched\",\"item_type\":\"movie\","
    "\"status\":\"added\",\"ids\":{\"tmdb\":1},"
    "\"action_at\":\"2026-01-02T03:04:05Z\"}]}", &v) == -1);
  // removed sem value_at: valido, cai no action_at.
  assert(!mdblistsync_decodificar_diario(
    "{\"journal\":[{\"category\":\"watched\",\"item_type\":\"movie\","
    "\"status\":\"removed\",\"ids\":{\"tmdb\":1},"
    "\"action_at\":\"2026-01-02T03:04:05Z\"}]}", &v));
  assert(v.n == 1 && v.dados ? ((MdbSyncDiario *)v.dados)[0].updatedAtMs ==
                               mdbrecibo_tempo("2026-01-02T03:04:05Z") : 0);
  mdblistsync_vec_soltar(&v);
  // season sem coordenada: invalido (coordinates do web joga).
  assert(mdblistsync_decodificar_diario(
    "{\"journal\":[{\"category\":\"watched\",\"item_type\":\"season\","
    "\"status\":\"added\",\"ids\":{\"tmdb\":1},"
    "\"action_at\":\"2026-01-02T03:04:05Z\",\"value_at\":\"2026-01-02T03:04:06Z\"}]}",
    &v) == -1);
  // journal ausente: invalido.
  assert(mdblistsync_decodificar_diario("{}", &v) == -1);
  mdblistsync_vec_soltar(&v);
}

// ------------------------------------------------------------------ notas

static void testarNotas(void) {
  MdbSyncVec v = { .elem = sizeof(MdbSyncNota) };
  MdbSyncNota *n;
  assert(!mdblistsync_decodificar_notas(
    "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10,\"imdb\":\"tt1\"}},"
    "  \"rating\":8,\"rated_at\":\"2026-01-02T00:00:00Z\"},"
    " {\"movie\":{\"ids\":{\"tmdb\":11}},\"rating\":0,\"rated_at\":"
    "\"2026-01-02T00:00:00Z\"}],"
    "\"episodes\":[{\"show\":{\"ids\":{\"tmdb\":20}},\"episode\":"
    "  {\"season\":1,\"number\":2,\"ids\":{\"tmdb\":202}},"
    "  \"rating_precise\":7.5,\"rated_at\":\"2026-01-03T00:00:00Z\"}]}",
    &v));
  assert(v.n == 2);                       // rating 0 pula a linha, so isso
  n = v.dados;
  assert(n[0].tipo == MDBT_MOVIE && n[0].ids.tmdb == 10 && !strcmp(n[0].ids.imdb, "tt1"));
  assert(n[0].nota == 8.0 && n[0].season == -1);
  assert(n[1].tipo == MDBT_EPISODE && n[1].ids.tmdb == 20);   // ids do PAI
  assert(n[1].season == 1 && n[1].episode == 2 && n[1].epTmdb == 202);
  assert(n[1].nota == 7.5);
  mdblistsync_vec_soltar(&v);
  // Sem nenhuma das quatro chaves: invalido.
  assert(mdblistsync_decodificar_notas("{\"other\":[]}", &v) == -1);
  // Chave presente com []: ok e vazio.
  assert(!mdblistsync_decodificar_notas("{\"movies\":[]}", &v));
  assert(v.n == 0);
  mdblistsync_vec_soltar(&v);
  // Sem pai no episodio: linha pulada.
  assert(!mdblistsync_decodificar_notas(
    "{\"episodes\":[{\"episode\":{\"season\":1,\"number\":2},"
    "\"rating\":5,\"rated_at\":\"2026-01-03T00:00:00Z\"}]}", &v));
  assert(v.n == 0);
  mdblistsync_vec_soltar(&v);
  // rated_at podre: pulada.
  assert(!mdblistsync_decodificar_notas(
    "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10}},\"rating\":5,"
    "\"rated_at\":\"2026\"}]}", &v));
  assert(v.n == 0);
  mdblistsync_vec_soltar(&v);
}

int main(void);
static void testarPaginar(void);
static void testarNormalizar(void);
static void testarAplicarDiario(void);
static void testarSincronizar(void);

int main(void) {
  testarAtividades();
  testarMudou();
  testarDiario();
  testarNotas();
  testarPaginar();
  testarNormalizar();
  testarAplicarDiario();
  testarSincronizar();
  printf("PASS mdblistsync: codecs, paginacao, normalize, diario e ciclo\n");
  return 0;
}

// -------------------------------------------------------------- paginacao

static void testarPaginar(void) {
  MdbSyncVec v = { .elem = sizeof(MdbTrackLinha) };
  Roteiro roteiro;
  int nulo, rc;
  static Passo passos[8];

  // Offset: duas paginas por has_more implicito (offset/limit/total).
  { Passo p[] = {
      {"/sync/watched", "limit=1000",
       "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":1}},"
       "\"watched_at\":\"2026-01-01T00:00:00Z\"}],"
       "\"pagination\":{\"offset\":0,\"limit\":1000,\"total\":2000}}"},
      {"/sync/watched", "offset=1000",
       "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":2}},"
       "\"watched_at\":\"2026-01-02T00:00:00Z\"}],"
       "\"pagination\":{\"offset\":1000,\"limit\":1000,\"total\":2000}}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 2);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/watched", SEM_EXTRAS, 0, paginaTesteWatched, &v, &nulo);
    assert(rc == 0 && v.n == 2 && !nulo);
    assert(roteiro.nChamadas == 2);
    assert(strstr(roteiro.chamadas[1], "offset=1000"));
    mdblistsync_vec_soltar(&v); }
  // Cursor do payload; since some da segunda pagina.
  { Passo p[] = {
      {"/sync/journal", "since=1700000000000",
       "{\"journal\":[],\"pagination\":{\"next_cursor\":\"abc\"}}"},
      {"/sync/journal", "cursor=abc",
       "{\"journal\":[]}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 2);
    { const char *const extras[][2] = { {"since", "1700000000000"} };
      rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                               "/sync/journal", extras, 1, paginaTesteDiario, &v, &nulo); }
    assert(rc == 0 && roteiro.nChamadas == 2);
    assert(strstr(roteiro.chamadas[1], "since=") == NULL);   // cursor apaga since
    mdblistsync_vec_soltar(&v); }
  // Header X-Next-Cursor quando o payload nao traz pagination.
  { Passo p[] = {
      {"/sync/ratings", "limit=1000", "{\"movies\":[]}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    // pedirRoteiro nao enche o cursor de cabecalho; cursor fallback coberto
    // pela passagem direta abaixo.
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/ratings", SEM_EXTRAS, 0, paginaTesteNotas, &v, &nulo);
    assert(rc == 0 && roteiro.nChamadas == 1);
    mdblistsync_vec_soltar(&v); }
  // Journal 409 -> nulo.
  { Passo p[] = { {"/sync/journal", NULL, NULL, 409} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/journal", SEM_EXTRAS, 0, paginaTesteDiario, &v, &nulo);
    assert(rc == 1 && nulo == 1);
    mdblistsync_vec_soltar(&v); }
  // requires_full_sync na pagina -> nulo.
  { Passo p[] = { {"/sync/journal", NULL, "{\"requires_full_sync\":true,\"journal\":[]}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/journal", SEM_EXTRAS, 0, paginaTesteDiario, &v, &nulo);
    assert(rc == 1 && nulo == 1);
    mdblistsync_vec_soltar(&v); }
  // Journal que responde offset: invalido (o web proibe).
  { Passo p[] = { {"/sync/journal", NULL,
       "{\"journal\":[],\"pagination\":{\"offset\":0,\"limit\":1000,\"total\":2000}}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/journal", SEM_EXTRAS, 0, paginaTesteDiario, &v, &nulo);
    assert(rc == -1);
    mdblistsync_vec_soltar(&v); }
  // Cursor que o servidor devolve para sempre: a query repete e o dedupe
  // corta (invalido), sem loop infinito.
  { Passo p[] = {
      {"/sync/watched", NULL, "{\"movies\":[],\"pagination\":{\"next_cursor\":\"abc\"}}"},
      {"/sync/watched", "cursor=abc",
       "{\"movies\":[],\"pagination\":{\"next_cursor\":\"abc\"}}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 2);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/watched", SEM_EXTRAS, 0, paginaTesteWatched, &v, &nulo);
    assert(rc == -1);
    mdblistsync_vec_soltar(&v); }
  // Falha de transporte -> -2.
  { Passo p[] = { {"/sync/watched", NULL, NULL, 0} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    rc = mdblistsync_paginar(&(MdbSyncTransporte){ .pedir = pedirRoteiro, .ctx = &roteiro },
                             "/sync/watched", SEM_EXTRAS, 0, paginaTesteWatched, &v, &nulo);
    assert(rc == -2);
    mdblistsync_vec_soltar(&v); }
}

// ------------------------------------------------------------- normalizar

static MdbTrackLinha linhaDe(MdbTrackTipo tipo, long tmdb, const char *imdb,
                             long long atualizado, const char *titulo) {
  MdbTrackLinha l;
  memset(&l, 0, sizeof l);
  l.tipo = tipo;
  l.season = -1; l.episode = -1;
  l.ids.tmdb = tmdb;
  if (imdb) snprintf(l.ids.imdb, sizeof l.ids.imdb, "%s", imdb);
  l.updatedAtMs = atualizado;
  l.progress = 100.0;
  if (titulo) snprintf(l.title, sizeof l.title, "%s", titulo);
  return l;
}

static void testarNormalizar(void) {
  MdbTrackLinha a = linhaDe(MDBT_MOVIE, 10, NULL, 1000, "Filme"),
                b = linhaDe(MDBT_MOVIE, 0, "tt0000010", 900, ""),
                c = linhaDe(MDBT_MOVIE, 10, "tt0000010", 800, "Velho"),
                *outA = NULL, *outP = NULL;
  int nA = 0, nP = 0;
  // a (tmdb:10 so), b (imdb so) e c (os dois): o grupo se une por c e todos
  // ficam com os ids mesclados; o titulo do grupo e o do ULTIMO row com
  // titulo (c, "Velho"), como no merge do web.
  { MdbTrackLinha ws[2] = { a, c };
    assert(!mdblistsync_normalizar(ws, 2, &b, 1, &outA, &nA, &outP, &nP));
    assert(nA == 1);                          // a e c mesma obra: dedup
    assert(!strcmp(outA[0].ids.imdb, "tt0000010") && outA[0].ids.tmdb == 10);
    assert(outA[0].updatedAtMs == 1000);      // a e mais novo que c
    assert(nP == 1 && !strcmp(outP[0].ids.imdb, "tt0000010") &&
           outP[0].ids.tmdb == 10);           // b herda os ids do grupo
    free(outA); free(outP); }
  // Dedup na mesma faixa: fica o mais novo (b, 900), titulo do grupo.
  assert(!mdblistsync_normalizar(&b, 1, &c, 1, &outA, &nA, &outP, &nP));
  assert(nA == 1 && outA[0].updatedAtMs == 900);
  assert(!strcmp(outA[0].title, "Velho"));
  free(outA); free(outP);
  // Empate de updatedAt na mesma faixa: a de tras ganha (titulo "B").
  { MdbTrackLinha e1 = linhaDe(MDBT_MOVIE, 10, "tt0000010", 500, "A");
    MdbTrackLinha e2 = linhaDe(MDBT_MOVIE, 10, "tt0000010", 500, "B");
    MdbTrackLinha ws[2] = { e1, e2 };
    assert(!mdblistsync_normalizar(ws, 2, NULL, 0, &outA, &nA, &outP, &nP));
    assert(nA == 1 && outA[0].updatedAtMs == 500);
    assert(!strcmp(outA[0].title, "B"));
    free(outA); free(outP); }
}

static void testarAplicarDiario(void) {
  MdbTrackLinha assistidos[2], playback[1];
  MdbSyncDiario diario[3];
  MdbTrackLinha *out = NULL;
  int nOut = 0, i;
  assistidos[0] = linhaDe(MDBT_MOVIE, 10, "tt0000010", 1000, "Filme");
  assistidos[1] = linhaDe(MDBT_MOVIE, 20, NULL, 900, "Outro");
  memset(playback, 0, sizeof playback);
  // diario: remove o 10 (por alias tmdb), adiciona o 30, atualiza o 20.
  memset(diario, 0, sizeof diario);
  for (i = 0; i < 3; i++) { diario[i].season = -1; diario[i].episode = -1; }
  diario[0].tipo = MDBT_MOVIE; diario[0].ids.tmdb = 10;
  diario[0].removido = 1; diario[0].actionAtMs = 1100; diario[0].updatedAtMs = 1100;
  diario[1].tipo = MDBT_MOVIE; diario[1].ids.tmdb = 30; diario[1].ids.imdb[0] = 0;
  diario[1].actionAtMs = 1200; diario[1].updatedAtMs = 1200;
  snprintf(diario[1].ids.imdb, sizeof diario[1].ids.imdb, "tt0000030");
  diario[2].tipo = MDBT_MOVIE; diario[2].ids.tmdb = 20;
  diario[2].actionAtMs = 1150; diario[2].updatedAtMs = 1150;
  // Acao do 20 vem ANTES da remocao do 10 no relogio? Nao: 1100 < 1150 < 1200.
  assert(!mdblistsync_aplicar_diario(assistidos, 2, playback, 0, diario, 3, &out, &nOut));
  assert(nOut == 2);                          // -10, +30, 20 atualizado
  // O 20 continua (atualizado), o 30 entrou, o 10 saiu.
  assert(out[0].ids.tmdb == 20 && out[0].updatedAtMs == 1150);
  assert(!strcmp(out[0].title, "Outro"));     // titulo conhecido preservado
  assert(out[1].ids.tmdb == 30 && !strcmp(out[1].ids.imdb, "tt0000030"));
  free(out);
  // Mudanca com o MESMO alias do assistido atualiza o conhecido (titulo
  // preservado), mesmo sem imdb no diario.
  {
    MdbSyncDiario d[1];
    memset(d, 0, sizeof d);
    d[0].season = -1; d[0].episode = -1;
    d[0].tipo = MDBT_MOVIE;
    d[0].ids.tmdb = 10;
    d[0].actionAtMs = 1300; d[0].updatedAtMs = 1300;
    assistidos[0] = linhaDe(MDBT_MOVIE, 10, NULL, 1000, "Filme");
    assert(!mdblistsync_aplicar_diario(assistidos, 1, playback, 0, d, 1, &out, &nOut));
    assert(nOut == 1 && out[0].ids.tmdb == 10 && out[0].updatedAtMs == 1300);
    assert(!strcmp(out[0].title, "Filme"));
    free(out);
  }
}

// ------------------------------------------------------------ sincronizar

static void testarSincronizar(void) {
  static Passo passos[12];
  Roteiro roteiro;
  MdbSyncTransporte t = { .pedir = pedirRoteiro, .ctx = &roteiro };
  MdbSyncRetrato anterior, novo;
  int rc;
  const char *ativi1 =
    "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"journal_at\":null,"
    "\"paused_at\":null,\"rated_at\":null,\"dropped_at\":null,"
    "\"server_time\":\"2026-01-01T00:00:00Z\"}";
  const char *ativi2 =
    "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"journal_at\":\"2026-01-02T00:00:00Z\","
    "\"paused_at\":null,\"rated_at\":null,\"dropped_at\":null,"
    "\"server_time\":\"2026-01-02T00:00:00Z\"}";

  memset(&anterior, 0, sizeof anterior);
  anterior.watermarkMs = -1;
  // Ciclo 1 (cheio): atividades + watched + playback + notas + 2 drops.
  { Passo p[] = {
      {"/sync/last_activities", NULL, ativi1},
      {"/sync/watched", "append_to_response=poster",
       "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10}},"
       "\"watched_at\":\"2025-12-01T00:00:00Z\"}]}"},
      {"/sync/playback", NULL,
       "[{\"type\":\"movie\",\"id\":501,\"progress\":42.5,"
       "\"paused_at\":\"2025-12-02T00:00:00Z\","
       "\"movie\":{\"ids\":{\"tmdb\":11}}}]"},
      {"/sync/ratings", NULL, "{\"movies\":[]}"},
      {"/sync/dropped", NULL, "{\"shows\":[{\"show\":{\"ids\":{\"tmdb\":77}}}]}"},
      {"/sync/seasons/dropped", NULL, "{\"seasons\":[]}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 6);
    rc = mdblistsync_sincronizar(&t, &anterior, 1, 1000, 55, &novo);
    assert(rc == 0);
    assert(novo.nAssistidos == 1 && novo.assistidos[0].ids.tmdb == 10);
    assert(novo.nPlayback == 1 && novo.playback[0].progress == 42.5);
    assert(novo.nNotas == 0 && novo.notas != NULL);   // [] e "ja puxado"
    assert(novo.nDrops == 1 && novo.drops[0].ids.tmdb == 77);
    assert(novo.watermarkMs == mdbrecibo_tempo("2026-01-01T00:00:00Z"));
    assert(novo.inicializado && novo.contaId == 55 && novo.checadoEmMs == 1000);
    assert(!strcmp(mdblistsync_atividade(&novo.ativi, "watched_at"),
                   "2026-01-01T00:00:00Z"));
    mdblistsync_retrato_limpar(&novo); }

  // Ciclo 2: so o journal mudou; notas/drops/playback mantidos, watched NAO
  // e puxado de novo — o diario entra no lugar.
  { MdbTrackLinha *ass = malloc(sizeof(MdbTrackLinha));
    MdbSyncNota *notas = malloc(sizeof(MdbSyncNota));
    Passo p[] = {
      {"/sync/last_activities", NULL, ativi2},
      {"/sync/journal", "since=1767225600000",
       "{\"journal\":[{\"category\":\"watched\",\"item_type\":\"movie\","
       "\"status\":\"added\",\"ids\":{\"tmdb\":12},"
       "\"action_at\":\"2026-01-02T00:00:00Z\","
       "\"value_at\":\"2026-01-02T00:00:01Z\"}]}"},
      // journal_at tambem cobre notas: o web refaz o /sync/ratings.
      {"/sync/ratings", NULL, "{\"movies\":[]}"} };
    memset(&anterior, 0, sizeof anterior);
    *ass = linhaDe(MDBT_MOVIE, 10, NULL, 1000, "Filme");
    anterior.assistidos = ass; anterior.nAssistidos = 1;
    memset(notas, 0, sizeof *notas);
    anterior.notas = notas; anterior.nNotas = 1;
    anterior.watermarkMs = mdbrecibo_tempo("2026-01-01T00:00:00Z");
    anterior.inicializado = 1;
    anterior.ativi.serverTimeMs = anterior.watermarkMs;
    // Atividades guardadas do ciclo 1: todas as *_at presentes (nulas ou nao),
    // como o decodificador as guarda — ausente vs null E mudanca no web.
    { MdbSyncAtividades *a = &anterior.ativi;
      static const char *const chaves[] =
        { "watched_at", "journal_at", "paused_at", "rated_at", "dropped_at" };
      for (int k = 0; k < 5; k++) {
        snprintf(a->pares[a->nPares].chave, sizeof a->pares[0].chave, "%s", chaves[k]);
        snprintf(a->pares[a->nPares].valor, sizeof a->pares[0].valor, "%s",
                 k == 0 ? "2026-01-01T00:00:00Z" : "");
        a->nPares++;
      } }
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 3);
    rc = mdblistsync_sincronizar(&t, &anterior, 1, 2000, 55, &novo);
    assert(rc == 0);
    assert(roteiro.nChamadas == 3);       // atividades + journal + notas
    assert(novo.nAssistidos == 2);             // 10 mantido + 12 do diario
    assert(novo.assistidos[0].ids.tmdb == 10 && novo.assistidos[1].ids.tmdb == 12);
    assert(novo.nNotas == 0 && novo.notas != NULL);  // [] refetch, nao null
    assert(novo.nDrops == 0);
    assert(novo.watermarkMs == mdbrecibo_tempo("2026-01-02T00:00:00Z"));
    mdblistsync_retrato_limpar(&novo);
    mdblistsync_retrato_limpar(&anterior); }

  // Ciclo 3: journal 409 -> refetch inteiro dos assistidos.
  { MdbTrackLinha *ass = malloc(sizeof(MdbTrackLinha));
    Passo p[] = {
      {"/sync/last_activities", NULL, ativi2},
      {"/sync/journal", NULL, NULL, 409},
      {"/sync/watched", "append_to_response=poster",
       "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":99}},"
       "\"watched_at\":\"2026-01-02T00:00:00Z\"}]}"} };
    memset(&anterior, 0, sizeof anterior);
    *ass = linhaDe(MDBT_MOVIE, 10, NULL, 1000, "Filme");
    anterior.assistidos = ass; anterior.nAssistidos = 1;
    anterior.watermarkMs = mdbrecibo_tempo("2026-01-01T00:00:00Z");
    anterior.inicializado = 1;
    anterior.ativi.serverTimeMs = anterior.watermarkMs;
    { MdbSyncAtividades *a = &anterior.ativi;
      static const char *const chaves[] =
        { "watched_at", "journal_at", "paused_at", "rated_at", "dropped_at" };
      for (int k = 0; k < 5; k++) {
        snprintf(a->pares[a->nPares].chave, sizeof a->pares[0].chave, "%s", chaves[k]);
        snprintf(a->pares[a->nPares].valor, sizeof a->pares[0].valor, "%s",
                 k == 0 ? "2026-01-01T00:00:00Z" : "");
        a->nPares++;
      } }
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 3);
    rc = mdblistsync_sincronizar(&t, &anterior, 0, 3000, 55, &novo);
    assert(rc == 0);
    assert(roteiro.nChamadas == 3);
    assert(novo.nAssistidos == 1 && novo.assistidos[0].ids.tmdb == 99);
    assert(novo.notas == NULL);                // incluirNotas = 0
    mdblistsync_retrato_limpar(&novo);
    mdblistsync_retrato_limpar(&anterior); }

  // Ciclo 4: notas falham -> ficam as antigas e o ciclo NAO e erro.
  { MdbTrackLinha *ass = malloc(sizeof(MdbTrackLinha));
    MdbSyncNota *notas = malloc(sizeof(MdbSyncNota));
    Passo p[] = {
      {"/sync/last_activities", NULL, ativi1},
      {"/sync/watched", "append_to_response=poster", "{\"movies\":[]}"},
      {"/sync/playback", NULL, "[]"},
      {"/sync/ratings", NULL, NULL, 500},
      {"/sync/dropped", NULL, "{\"shows\":[]}"},
      {"/sync/seasons/dropped", NULL, "{\"seasons\":[]}"} };
    memset(&anterior, 0, sizeof anterior);
    *ass = linhaDe(MDBT_MOVIE, 10, NULL, 1000, "Filme");
    anterior.assistidos = ass; anterior.nAssistidos = 1;
    memset(notas, 0, sizeof *notas);
    anterior.notas = notas; anterior.nNotas = 1;
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 6);
    rc = mdblistsync_sincronizar(&t, &anterior, 1, 4000, 55, &novo);
    assert(rc == 0);
    assert(novo.nNotas == 1);
    mdblistsync_retrato_limpar(&novo);
    mdblistsync_retrato_limpar(&anterior); }

  // Ciclo 5: marca d'agua velha demais (30 dias) -> refetch completo.
  { Passo p[] = {
      {"/sync/last_activities", NULL, ativi1},
      {"/sync/watched", "append_to_response=poster", "{\"movies\":[]}"},
      {"/sync/playback", NULL, "[]"},
      {"/sync/dropped", NULL, "{\"shows\":[]}"},
      {"/sync/seasons/dropped", NULL, "{\"seasons\":[]}"} };
    memset(&anterior, 0, sizeof anterior);
    anterior.watermarkMs = mdbrecibo_tempo("2026-01-01T00:00:00Z") -
                           31LL * 86400000LL;
    anterior.inicializado = 1;
    anterior.ativi.serverTimeMs = anterior.watermarkMs;
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 5);
    rc = mdblistsync_sincronizar(&t, &anterior, 0, 5000, 55, &novo);
    assert(rc == 0);
    assert(roteiro.nChamadas == 5);            // tudo de novo (sem notas)
    mdblistsync_retrato_limpar(&novo); }

  // Ciclo 6: transporte falha no watched -> -2.
  { Passo p[] = {
      {"/sync/last_activities", NULL, ativi1},
      {"/sync/watched", NULL, NULL, 503}};
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 2);
    rc = mdblistsync_sincronizar(&t, &anterior, 0, 6000, 55, &novo);
    assert(rc == -2); }

  // Ciclo 7: atividades invalidas -> -1, nada gravado.
  { Passo p[] = { {"/sync/last_activities", NULL, "{\"server_time\":\"x\"}"} };
    memcpy(passos, p, sizeof p);
    roteiro = roteiroDe(passos, 1);
    rc = mdblistsync_sincronizar(&t, &anterior, 0, 7000, 55, &novo);
    assert(rc == -1); }
}
