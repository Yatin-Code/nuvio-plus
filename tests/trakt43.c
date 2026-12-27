// Paridade T147-T149 e T152-T153 (data/repository/trakt*.test.mjs do web 1.8.2),
// offline: fixtures na mao, sem rede, sem SDL, sem conta.
//
//   T147 traktCalendarSiblings     -> trakt_irmaos_ids
//   T148 traktEpisodeMappingService-> trakt_ep_resolver / trakt_ep_remapear /
//                                     trakt_itens_para_trakt
//   T149 traktLibraryActivityRefresh-> trakt_biblioteca_decidir / _aplicar /
//                                     trakt_lista_nao_mudada
//   T152 traktWatchedShowReset     -> trakt_temporada_contada (+ especiais)
//   T153 traktWatchedStats         -> trakt_stats_contar
//
// Cenarios onde o modulo puro do web respondeu (node, episodeMapping.js) ficam
// com o valor esperado citado no comentario.
#include "trakt.h"
#include "rede.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int falhas;
#define CONFERE(c, ...) do { if (!(c)) { printf("FALHOU: " __VA_ARGS__); printf("\n"); falhas++; } } while (0)

// ---- stubs de ligacao (o teste nao sai a rede; trakt.c exige os simbolos) ----
const char *cat_tipo_por_imdb(const char *imdb) { (void)imdb; return NULL; }
const char *nuvem_trakt_cliente(void) { return "fixture-client"; }
char *rede_postar_st(const char *url, int s, const char *const *c, const char *corpo, int *st) {
  (void)url; (void)s; (void)c; (void)corpo; if (st) *st = 0; return NULL;
}
void rede_resposta_limpar(RedeResposta *r) { (void)r; }
int rede_pedir(const RedePedido *p, RedeResposta *r) { (void)p; (void)r; return 0; }
char *rede_baixar_st_retry(const char *url, int s, const char *const *c, int *st, int *retry) {
  (void)url; (void)s; (void)c; if (retry) *retry = 0; if (st) *st = 0; return NULL;
}
char *rede_baixar(const char *url, int s) { (void)url; (void)s; return NULL; }
char *rede_apagar(const char *url, int s, const char *const *c, int *st) {
  (void)url; (void)s; (void)c; if (st) *st = 0; return NULL;
}
void rede_avisar_401(void (*cb)(const char *)) { (void)cb; }
unsigned long long cat_historico_geracao(void) { return 1; }
int cat_historico_definir_se_geracao(const char *id, const char *tipo, int visto,
                                     unsigned long long g) {
  (void)id; (void)tipo; (void)visto; (void)g; return 1;
}
void cat_historico_definir_id(const char *id, const char *tipo, int visto) {
  (void)id; (void)tipo; (void)visto;
}
const char *i18n(const char *s) { return s; }
const char *ajustes_tmdb_idioma(void) { return "en-US"; }
int ajustes_tmdb_cw(void) { return 0; }
const char *desc_chave_tmdb(void) { return ""; }
const char *desc_tmdb_idioma(void) { return "en"; }
int ajustes_cw_proximo(void) { return 1; }
int cwo_conta_a_seguir(const char *id) { (void)id; return 0; }
void cwo_conta_trocar(const char *a, const char *b) { (void)a; (void)b; }
void cwo_marcar_estreia(const char *id, long long ms) { (void)id; (void)ms; }
int cwo_virada_aceita(long long e, long long a) { (void)e; (void)a; return 1; }
unsigned int SDL_GetTicks(void) { return 0; }
void marco(const char *m) { (void)m; }

// --------------------------------------------------------------- ajudas
static void ep(TraktEp *v, int t, int e, const char *titulo, long long estreiaMs) {
  memset(v, 0, sizeof *v);
  v->temporada = t; v->episodio = e; v->estreiaMs = estreiaMs;
  if (titulo) snprintf(v->titulo, sizeof v->titulo, "%s", titulo);
}
static int contemAlias(const TraktIrmaos *i, const char *alias) {
  for (int k = 0; k < i->nIrmaos; k++) if (!strcmp(i->irmaos[k], alias)) return 1;
  return 0;
}
static const TraktIrmaos *buscaIrmaos(const TraktIrmaos *v, int n, const char *alias) {
  for (int k = 0; k < n; k++) if (!strcmp(v[k].alias, alias)) return &v[k];
  return NULL;
}

// =================================================================== T147
static void t147(void) {
  printf("== T147 traktCalendarSiblings\n");
  TraktSerieIds a, unica, outra, especial;
  TraktIrmaos saida[12];
  int n;

  memset(&a, 0, sizeof a);
  snprintf(a.imdb, sizeof a.imdb, "tt1"); a.tmdb = 10; a.trakt = 100;
  n = trakt_irmaos_ids(&a, 1, saida, 12);
  CONFERE(n == 3, "tres aliases, veio %d", n);
  const TraktIrmaos *imdb = buscaIrmaos(saida, n, "tt1");
  const TraktIrmaos *tmdb = buscaIrmaos(saida, n, "tmdb:10");
  const TraktIrmaos *trakt = buscaIrmaos(saida, n, "trakt:100");
  CONFERE(imdb && tmdb && trakt, "todos os aliases presentes");
  CONFERE(imdb && imdb->nIrmaos == 2 && !imdb->ambiguo &&
          contemAlias(imdb, "tmdb:10") && contemAlias(imdb, "trakt:100"),
          "tt1 -> tmdb:10 e trakt:100");
  CONFERE(tmdb && tmdb->nIrmaos == 2 &&
          contemAlias(tmdb, "trakt:100") && contemAlias(tmdb, "tt1"),
          "tmdb:10 -> trakt:100 e tt1");

  memset(&unica, 0, sizeof unica);
  snprintf(unica.imdb, sizeof unica.imdb, "tt1");
  n = trakt_irmaos_ids(&unica, 1, saida, 12);
  CONFERE(n == 0, "id unico nao cria irmaos (veio %d)", n);

  memset(&outra, 0, sizeof outra);
  snprintf(outra.imdb, sizeof outra.imdb, "tt1"); outra.tmdb = 20;
  TraktSerieIds duas[2] = {a, outra};
  n = trakt_irmaos_ids(duas, 2, saida, 12);
  const TraktIrmaos *colisao = buscaIrmaos(saida, n, "tt1");
  CONFERE(colisao && colisao->ambiguo && colisao->nIrmaos == 1 &&
          !strcmp(colisao->irmaos[0], "__ambiguous__"),
          "alias em duas series fica ambiguo");
  const TraktIrmaos *soDez = buscaIrmaos(saida, n, "tmdb:10");
  CONFERE(soDez && !soDez->ambiguo && soDez->nIrmaos == 2 &&
          contemAlias(soDez, "tt1") && contemAlias(soDez, "trakt:100"),
          "alias sem colisao segue com os irmaos da propria serie");

  memset(&especial, 0, sizeof especial);
  snprintf(especial.imdb, sizeof especial.imdb, "tt2"); especial.tvdb = 7;
  snprintf(especial.slug, sizeof especial.slug, "serie-x");
  n = trakt_irmaos_ids(&especial, 1, saida, 12);
  const TraktIrmaos *tvdb = buscaIrmaos(saida, n, "tvdb:7");
  const TraktIrmaos *slug = buscaIrmaos(saida, n, "serie-x");
  CONFERE(tvdb && slug && contemAlias(tvdb, "serie-x") && contemAlias(slug, "tt2"),
          "tvdb e slug tambem sao aliases");
  CONFERE(trakt_irmaos_ids(NULL, 0, saida, 12) == 0, "sem series, sem saida");
  CONFERE(trakt_irmaos_ids(&a, 1, NULL, 0) == 0, "sem vetor, sem escrever");
}

// =================================================================== T148
static void t148(void) {
  printf("== T148 traktEpisodeMappingService\n");
  TraktEp addon[420], provedor[420], saida;
  int na = 0, np = 0;

  // Caso 1: addon S1E24 + S2E24, Trakt sem dados -> UNAVAILABLE (nao UNCHANGED).
  for (int e = 1; e <= 24; e++) ep(&addon[na++], 1, e, NULL, 0);
  for (int e = 1; e <= 24; e++) ep(&addon[na++], 2, e, NULL, 0);
  CONFERE(trakt_ep_resolver(addon, na, provedor, 0, 2, 1, NULL, NULL, &saida) ==
          TRAKT_EP_INDISPONIVEL,
          "trakt indisponivel reporta indisponivel");

  // Caso 2: addon [13,50], Trakt [15,50]: quem ja viu S2E15 mantem o numero.
  na = np = 0;
  for (int e = 1; e <= 13; e++) ep(&addon[na++], 1, e, NULL, 0);
  for (int e = 1; e <= 50; e++) ep(&addon[na++], 2, e, NULL, 0);
  for (int e = 1; e <= 15; e++) ep(&provedor[np++], 1, e, NULL, 0);
  for (int e = 1; e <= 50; e++) ep(&provedor[np++], 2, e, NULL, 0);
  CONFERE(!trakt_ep_estrutura_igual(addon, na, provedor, np),
          "estruturas 13/50 contra 15/50 diferem");
  CONFERE(trakt_ep_numeros_iguais(addon, na, provedor, np),
          "numeros de temporada iguais");
  CONFERE(trakt_ep_resolver(addon, na, provedor, np, 2, 15, NULL, NULL, &saida) ==
            TRAKT_EP_MAPEADO && saida.temporada == 2 && saida.episodio == 15,
          "S2E15 mantem o numero (veio T%dE%d)", saida.temporada, saida.episodio);

  // Caso 3: anime 20+346+50 no addon contra 366+50 no Trakt: S2E1 -> S1E21.
  na = np = 0;
  for (int e = 1; e <= 20; e++) ep(&addon[na++], 1, e, NULL, 0);
  for (int e = 1; e <= 346; e++) ep(&addon[na++], 2, e, NULL, 0);
  for (int e = 1; e <= 50; e++) ep(&addon[na++], 3, e, NULL, 0);
  for (int e = 1; e <= 366; e++) ep(&provedor[np++], 1, e, NULL, 0);
  for (int e = 1; e <= 50; e++) ep(&provedor[np++], 2, e, NULL, 0);
  CONFERE(trakt_ep_resolver(addon, na, provedor, np, 2, 1, NULL, NULL, &saida) ==
            TRAKT_EP_MAPEADO && saida.temporada == 1 && saida.episodio == 21,
          "anime dividido mapeia por indice para S1E21 (veio T%dE%d)",
          saida.temporada, saida.episodio);
}

// Resolver falso do caso 4, com a assinatura real.
static TraktEp t148Mapa;
static int resolverFalso(TraktItemEp *item, TraktEp *saida) {
  (void)item;
  *saida = t148Mapa;
  return TRAKT_EP_MAPEADO;
}
static int resolverIndisponivel(TraktItemEp *item, TraktEp *saida) {
  (void)item; (void)saida;
  return TRAKT_EP_INDISPONIVEL;
}
static int resolverInalterado(TraktItemEp *item, TraktEp *saida) {
  (void)item; (void)saida;
  return TRAKT_EP_INALTERADO;
}

static void t148itens(void) {
  printf("== T148 remapItemsToTrakt\n");
  TraktItemEp itens[5] = {
    { "tt1", 2, 1 }, { "tt1", 2, 2 }, { "tt1", 3, 4 }, { "tt2", 0, 0 }, { "tt1", 1, 1 }
  };
  ep(&t148Mapa, 1, 21, NULL, 0);
  int n = trakt_itens_para_trakt(itens, 5, resolverFalso);
  CONFERE(n == 5 && itens[0].temporada == 1 && itens[0].episodio == 21 &&
          itens[1].temporada == 1 && itens[1].episodio == 21,
          "mapeado troca o numero");
  n = trakt_itens_para_trakt(itens, 5, resolverIndisponivel);
  CONFERE(n == 1 && itens[0].temporada == 0 && itens[0].episodio == 0,
          "indisponivel sai do vetor, sem episodio fica (n=%d)", n);
  TraktItemEp mantem[3] = { { "tt1", 2, 1 }, { "tt2", 0, 0 }, { "tt1", 3, 4 } };
  n = trakt_itens_para_trakt(mantem, 3, resolverInalterado);
  CONFERE(n == 3 && mantem[0].temporada == 2 && mantem[2].episodio == 4,
          "inalterado e sem episodio passam intactos");
  CONFERE(trakt_itens_para_trakt(NULL, 0, resolverFalso) == 0, "vazio, nada a fazer");
}

// ======================= casos de remapeamento do modulo puro do web ====================
static void t148caminhos(void) {
  printf("== T148 caminhos do remapeamento (oraculo episodeMapping.js)\n");
  TraktEp S[5], T[5], saida;
  const long long h = 3600000LL;

  // S = 1..5 com S3/S4 sem estreia; T = mesmos numeros, +1h. Oraculo (node):
  //   S1E1 confirmado -> T1E1; S1E3 (sem data) ancorado -> T1E3;
  //   S1E4 (sem data) ancorado pela distancia 2 -> T1E4.
  ep(&S[0], 1, 1, NULL, 0); ep(&S[1], 1, 2, NULL, 100 * h);
  ep(&S[2], 1, 3, NULL, 0); ep(&S[3], 1, 4, NULL, 0); ep(&S[4], 1, 5, NULL, 400 * h);
  ep(&T[0], 1, 1, NULL, 1 * h); ep(&T[1], 1, 2, NULL, 101 * h);
  ep(&T[2], 1, 3, NULL, 201 * h); ep(&T[3], 1, 4, NULL, 301 * h);
  ep(&T[4], 1, 5, NULL, 401 * h);
  CONFERE(trakt_ep_remapear(1, 1, NULL, NULL, S, 5, T, 5, 0, &saida) &&
          saida.episodio == 1, "confirmado por estreia vizinha");
  CONFERE(trakt_ep_remapear(1, 3, NULL, NULL, S, 5, T, 5, 0, &saida) &&
          saida.episodio == 3, "sem data, ancorado no vizinho confirmado");
  CONFERE(trakt_ep_remapear(1, 4, NULL, NULL, S, 5, T, 5, 0, &saida) &&
          saida.episodio == 4, "sem data, ancorado a distancia 2");

  // Titulos (oraculo): origem Pilot/School contra alvo Beginning/Aula.
  ep(&S[0], 1, 1, "Pilot", 0); ep(&S[1], 1, 2, "School", 0);
  ep(&T[0], 1, 1, "Beginning", 0); ep(&T[1], 1, 2, "Aula", 0);
  CONFERE(trakt_ep_remapear(1, 1, NULL, "School", S, 2, T, 2, 0, &saida) &&
          saida.episodio == 1 && !strcmp(saida.titulo, "Beginning"),
          "titulo unico manda");
  CONFERE(trakt_ep_remapear(1, 2, NULL, NULL, S, 2, T, 2, 0, &saida) &&
          saida.episodio == 2, "sem titulo cai no indice");
  CONFERE(!trakt_ep_remapear(2, 1, NULL, NULL, S, 2, T, 2, 0, &saida),
          "episodio fora da origem nao mapeia");
  ep(&S[0], 1, 1, "Dup", 0); ep(&S[1], 1, 2, "Dup", 0);
  CONFERE(trakt_ep_remapear(1, 2, NULL, "Dup", S, 2, T, 2, 0, &saida) &&
          saida.episodio == 2, "titulo ambiguo cai no indice");
  // Mesmo numero preferido quando as temporadas batem.
  ep(&S[0], 1, 1, "Pilot", 0); ep(&S[1], 1, 2, "Escolha", 0);
  CONFERE(trakt_ep_remapear(1, 2, NULL, "Escolha", S, 2, T, 2, 1, &saida) &&
          saida.episodio == 2, "mesmo numero vence quando existe");
  CONFERE(!trakt_ep_remapear(1, 2, NULL, NULL, NULL, 0, T, 2, 0, &saida),
          "origem vazia nao mapeia");
}

// =================================================================== T149
static void t149(void) {
  printf("== T149 traktLibraryActivityRefresh\n");
  TraktBiblEstado e;
  TraktBiblPlano plano;
  const char *dia1 = "2026-12-01T00:00:00.000Z";
  const char *dia9 = "2026-12-09T00:00:00.000Z";
  const char *dia10 = "2026-12-10T00:00:00.000Z";
  const long long ms1 = 1764547200000LL;   // 2026-12-01T00:00:00Z
  const long long agora = ms1 + 3600000LL;

  memset(&e, 0, sizeof e);
  // Primeira leitura: sem copia guardada, tudo.
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){dia1, dia1}, agora, &plano) &&
          plano.completa && plano.watchlist && plano.listas,
          "primeira leitura e completa");
  CONFERE(trakt_biblioteca_aplicar(&e, &(TraktBiblAtividade){dia1, dia1}, agora, 1, 1) &&
          e.sincronizadoEm == agora && e.renovacaoCompletaEm == agora &&
          !strcmp(e.watchlistAtiv, dia1) && !strcmp(e.listasAtiv, dia1),
          "leitura boa avanca marcadores");

  // Atividade parada: nada a ler, so a hora da copia avanca.
  long long depois = agora + 60000;
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){dia1, dia1}, depois, &plano) &&
          !plano.watchlist && !plano.listas && !plano.completa,
          "atividade igual nao rele nada");
  CONFERE(trakt_biblioteca_aplicar(&e, NULL, depois, 0, 1) &&
          e.sincronizadoEm == depois && e.renovacaoCompletaEm == agora,
          "checada vazia so avanca a copia");

  // So a watchlist mudou.
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){dia9, dia1}, depois, &plano) &&
          plano.watchlist && !plano.listas,
          "watchlist mudada e lida sozinha");
  CONFERE(trakt_biblioteca_aplicar(&e, &(TraktBiblAtividade){dia9, dia1}, depois, 0, 1) &&
          !strcmp(e.watchlistAtiv, dia9) && !strcmp(e.listasAtiv, dia1),
          "marcador da watchlist avanca, o das listas nao");

  // Atividade ILEGIVEL nao conta como mudanca (Android isChanged): o web
  // recebe {watchlist:"", lists:""} quando a leitura falha.
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){NULL, NULL}, depois, &plano) &&
          !plano.watchlist && !plano.listas,
          "atividade ilegivel nao e mudanca");
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){NULL, dia10}, depois, &plano) &&
          !plano.watchlist && plano.listas,
          "ilegivel num campo, o outro campo segue valendo");

  // Listas mudaram: lista tocada re-le, lista intocada reaproveita a copia.
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){dia9, dia10}, depois, &plano) &&
          !plano.watchlist && plano.listas,
          "listas mudadas sao lidas sozinhas");
  CONFERE(trakt_lista_nao_mudada(dia1, dia1, 1) &&
          trakt_lista_nao_mudada("2026-12-01", "2026-12-01", 1),
          "lista intocada reaproveita itens guardados");
  CONFERE(!trakt_lista_nao_mudada(dia10, dia1, 1) &&
          !trakt_lista_nao_mudada(dia1, dia1, 0) &&
          !trakt_lista_nao_mudada(NULL, dia1, 1) &&
          !trakt_lista_nao_mudada(dia1, "", 1),
          "lista tocada, reordenada ou sem marca re-le");

  // Leitura FALHA nao mexe na copia nem nos marcadores.
  {
    TraktBiblEstado antes = e;
    CONFERE(!trakt_biblioteca_aplicar(&e, &(TraktBiblAtividade){dia10, dia10}, depois, 0, 0) &&
            !memcmp(&e, &antes, sizeof e),
            "leitura falha preserva copia e marcadores");
  }

  // Uma vez por dia tudo e lido de novo.
  long long diaSeguinte = e.renovacaoCompletaEm + (24LL * 60 * 60 * 1000);
  CONFERE(trakt_biblioteca_decidir(&e, &(TraktBiblAtividade){dia9, dia9}, diaSeguinte, &plano) &&
          plano.completa && plano.watchlist && plano.listas,
          "renovacao completa diaria");
}

// =================================================================== T152
static void t152(void) {
  printf("== T152 traktWatchedShowReset\n");
  // show: S1 com E1 visto 2026-01-01 e E2 visto 2026-03-01; reset em 2026-02-01.
  TraktEpVisto eps[2] = {
    { 1, 1, 1767226800000LL },   // 2026-01-01T10:00:00Z
    { 2, 1, 1772350800000LL }    // 2026-03-01T10:00:00Z
  };
  TraktTemporada s1 = { 1, eps, 2 };
  TraktSerieVista serie = { 30, 1769904000000LL, &s1, 1, NULL, 0 };  // reset 2026-02-01
  TraktEpVisto contados[2];

  int n = trakt_temporada_contada(&s1, serie.resetMs, contados, 2);
  CONFERE(n == 1 && contados[0].numero == 2,
          "episodio visto antes do reset nao conta (n=%d)", n);
  CONFERE(trakt_temporada_contada(&s1, 0, contados, 2) == 2 &&
          contados[0].numero == 1 && contados[1].numero == 2,
          "sem reset, os dois contam");

  // Especiais (T0) ficam de fora das temporadas que contam, mas tem filtro proprio.
  TraktEpVisto epsEsp[2] = {
    { 1, 1, 1767226800000LL }, { 2, 1, 1772350800000LL }
  };
  TraktTemporada esp = { 0, epsEsp, 2 };
  TraktSerieVista comEspecial = { 30, 1769904000000LL, &s1, 1, &esp, 1 };
  n = trakt_temporada_contada(&esp, comEspecial.resetMs, contados, 2);
  CONFERE(n == 1 && contados[0].numero == 2,
          "especial antes do reset nao conta (n=%d)", n);
  // E quem conta estatistica usa TODOS (cada play), reset a parte.
  TraktStats st = trakt_stats_contar(NULL, 0, &serie, 1);
  CONFERE(st.series == 1 && st.episodios == 2,
          "estatistica conta todo play mesmo com reset (s=%d e=%d)",
          st.series, st.episodios);

  // Temporada inteira antes do reset deixa de existir.
  TraktEpVisto epsVelhos[1] = { { 5, 2, 1767226800000LL } };
  TraktTemporada velha = { 1, epsVelhos, 1 };
  CONFERE(trakt_temporada_contada(&velha, serie.resetMs, contados, 2) == 0,
          "temporada vazia depois do reset sai");
  CONFERE(trakt_temporada_contada(&velha, serie.resetMs, NULL, 0) == 0,
          "sem vetor de saida tambem responde");
}

// =================================================================== T153
static void t153(void) {
  printf("== T153 traktWatchedStats\n");
  // Fixture do teste do web: 1 filme (2 plays, 120min), 1 serie (45min,
  // S1E1 plays 1, S1E2 plays 2) e 1 serie sem temporadas.
  TraktFilmeVisto filmes[2] = { { 2, 120 }, { 0, 90 } };
  TraktEpVisto eps[2] = { { 1, 1, 0 }, { 2, 2, 0 } };
  TraktTemporada t1 = { 1, eps, 2 };
  TraktSerieVista series[2] = {
    { 45, 0, &t1, 1, NULL, 0 },
    { 30, 0, NULL, 0, NULL, 0 }
  };
  TraktStats st = trakt_stats_contar(filmes, 2, series, 2);
  CONFERE(st.filmes == 1, "filmes vistos = 1 (veio %d)", st.filmes);
  CONFERE(st.series == 1, "series vistas = 1 (veio %d)", st.series);
  CONFERE(st.episodios == 2, "episodios vistos = 2 (veio %d)", st.episodios);
  CONFERE(st.horas == 6, "horas = floor((120*2 + 45*3)/60) = 6 (veio %d)", st.horas);
  st = trakt_stats_contar(NULL, 0, NULL, 0);
  CONFERE(!st.filmes && !st.series && !st.episodios && !st.horas, "vazio zera");
}

// ------------------- stubs de rede para o linker (nunca chamados) --------
static void limites(void) {
  static TraktEp a[129], b[129];
  for (int i = 0; i < 129; i++) a[i].temporada = b[i].temporada = i + 1;
  b[128].temporada++;
  CONFERE(!trakt_ep_estrutura_igual(a, 129, b, 129), "temporada 129 diferente");
  CONFERE(!trakt_ep_numeros_iguais(a, 129, b, 129), "numeros alem de 128");
  CONFERE(trakt_ep_estrutura_igual(a, 129, a, 129), "temporadas iguais alem de 128");
  TraktItemEp item = {"tt1", 1, 2};
  t148Mapa = (TraktEp){0};
  CONFERE(!trakt_itens_para_trakt(&item, 1, resolverFalso), "mapeamento invalido nao grava");
  TraktEpVisto eps[] = {{1,1,10},{2,2,20}}, out[1];
  TraktTemporada t = {1, eps, 2};
  CONFERE(trakt_temporada_contada(&t, 0, out, 1) == 1, "respeita capacidade da saida");
  t.numero = 0;
  TraktSerieVista serie = {30,0,&t,1,NULL,0};
  CONFERE(!trakt_stats_contar(NULL,0,&serie,1).episodios, "ignora especiais misturados");
}

int main(void) {
  t147();
  t148();
  t148itens();
  t148caminhos();
  t149();
  t152();
  t153();
  limites();
  if (falhas) { printf("trakt43: %d falha(s)\n", falhas); return 1; }
  printf("trakt43: ok\n");
  return 0;
}
