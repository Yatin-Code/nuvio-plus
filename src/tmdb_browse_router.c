// ROTEADOR DO TMDB ENTITY BROWSE (checkpoint 21). Espelha o
// TmdbMetadataService.fetchEntityBrowse do web:
//   js/core/tmdb/tmdbMetadataServiceMethods-01-fetch-enrichment.js:180-259
//   (cabecalho + uma pagina de cada fileira; fileiras vazias descartadas;
//    sem cabecalho e sem fileiras -> erro "Could not load %1$s")
//   js/core/tmdb/tmdbMetadataServiceHelpers-03-fetch-tmdb-images.js:152-215
//   (buildEntityMediaOrder, entitySortBy, mapEntityDiscoverResult,
//    fallbackEntityHeader)
//   js/core/tmdb/tmdbMetadataServiceHelpers-01-tmdb-base-url.js:15-34
//   (tamanhos de imagem: entityPoster w500, entityBackdrop w780,
//    entityLogo w500, backdrop w1280; ENTITY_RAIL_MAX_ITEMS 20;
//    TOP_RATED_VOTE_COUNT_FLOOR 200)
//
// O fio de fundo publica num retrato proprio (sob trava); o loop de UI copia
// para a tela no bombeio — a tela nunca e tocada de fora do fio dela. A
// geracao descarta resultados de uma entidade que ja fechou, como o loadToken
// oficial descarta a resposta de uma rota que saiu.
#ifdef NV_TPK_NUVIO_HOME
#include "tmdb_browse_router.h"
#include "catalogo.h"
#include "contapend.h"
#include "descoberta.h"
#include "detail.h"
#include "idioma.h"
#include "js.h"
#include "rede.h"
#include "salvos.h"
#include "visto.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TMB_TMDB "https://api.themoviedb.org/3"
// ENTITY_RAIL_MAX_ITEMS e TOP_RATED_VOTE_COUNT_FLOOR oficiais.
#define TMB_ITENS_POR_PAGINA 20
#define TMB_VOTOS_TOP_RATED  200

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static unsigned    geracao;
static TmdbBrowseParams pars;
static int detalheOrigem = -1;

// Retratos que o fio entrega e o bombeio consome (um por vez de cada tipo).
static TmdbBrowseCabeca  cabPronto;   // valido quando prontoFlag
static TmdbBrowseFileira fsPronto[NV_TMB_FILEIRAS_MAX];
static int               nFsPronto, prontoFlag;
static char              msgFalha[160];
static int               falhaFlag;
static char              pagChave[64];  // valido quando pagProntoFlag
static int               pagPagina;
static TmdbBrowseFileira pagFileira;
static int               pagProntoFlag;

// --- URL das fileiras: fetchEntityRailPage (fetch-enrichment.js:280-338) -----

static void hojeStr(char *dst, size_t n) {
  time_t t = time(NULL);
  struct tm tmv;
  if (localtime_r(&t, &tmv))
    snprintf(dst, n, "%04d-%02d-%02d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
  else snprintf(dst, n, "9999-12-31");
}

// entitySortBy (helpers-03:159-167).
static const char *ordenarPor(const char *mt, const char *rail) {
  if (!strcmp(rail, "top_rated")) return "vote_average.desc";
  if (!strcmp(rail, "recent"))
    return !strcmp(mt, "tv") ? "first_air_date.desc" : "primary_release_date.desc";
  return "popularity.desc";
}

// buildEntityMediaOrder (helpers-03:152-157): rede so tem tv; companhia
// comeca pelo tipo do titulo e segue para o outro.
static int ordemMidia(const char *kind, const char *fonte, char mts[2][8]) {
  if (!strcmp(kind, "network")) {
    snprintf(mts[0], 8, "tv");
    return 1;
  }
  if (!strcmp(fonte, "movie")) {
    snprintf(mts[0], 8, "movie"); snprintf(mts[1], 8, "tv");
  } else {
    snprintf(mts[0], 8, "tv"); snprintf(mts[1], 8, "movie");
  }
  return 2;
}

static void montarUrlFileira(const char *kind, long id, const char *mt,
                             const char *rail, int pagina, char *url, size_t n) {
  char hoje[12];
  hojeStr(hoje, sizeof hoje);
  snprintf(url, n,
           "%s/discover/%s?api_key=%s&language=%s&page=%d&sort_by=%s",
           TMB_TMDB, mt, desc_chave_tmdb(), desc_tmdb_idioma(), pagina,
           ordenarPor(mt, rail));
  if (!strcmp(kind, "company"))
    snprintf(url + strlen(url), n - strlen(url), "&with_companies=%ld", id);
  else
    snprintf(url + strlen(url), n - strlen(url),
             "&with_networks=%ld&with_status=0|3|4", id);
  if (!strcmp(mt, "tv") && (!strcmp(rail, "recent") || !strcmp(kind, "network")))
    snprintf(url + strlen(url), n - strlen(url), "&first_air_date.lte=%s", hoje);
  else if (!strcmp(rail, "recent"))
    snprintf(url + strlen(url), n - strlen(url), "&primary_release_date.lte=%s", hoje);
  if (!strcmp(rail, "top_rated"))
    snprintf(url + strlen(url), n - strlen(url), "&vote_count.gte=%d",
             TMB_VOTOS_TOP_RATED);
}

// --- parse do discover: mapEntityDiscoverResult (helpers-03:169-194) ---------

static void caminhoImagem(const char *caminho, const char *tamanho,
                          char *dst, size_t n) {
  if (!caminho || caminho[0] != '/') { dst[0] = 0; return; }
  snprintf(dst, n, "https://image.tmdb.org/t/p/%s%s", tamanho, caminho);
}

// Devolve 1 quando o item vale (titulo + id + arte), como o filtro da oficial
// (mapEntityDiscoverResult devolve null e o map descarta).
static int lerItem(const char *p, const char *fim, const char *mt,
                   TmdbBrowseItem *it) {
  char titulo[128] = "", data[16] = "", caminho[160] = "";
  long id;
  memset(it, 0, sizeof *it);
  if (!js_texto(p, fim, "title", titulo, sizeof titulo) &&
      !js_texto(p, fim, "name", titulo, sizeof titulo) &&
      !js_texto(p, fim, "original_title", titulo, sizeof titulo) &&
      !js_texto(p, fim, "original_name", titulo, sizeof titulo)) return 0;
  id = (long)js_num(p, fim, "id", 0);
  if (id <= 0) return 0;
  caminho[0] = 0;
  js_texto(p, fim, "poster_path", caminho, sizeof caminho);
  caminhoImagem(caminho, "w500", it->poster, sizeof it->poster);
  if (!it->poster[0]) {
    caminho[0] = 0;
    js_texto(p, fim, "backdrop_path", caminho, sizeof caminho);
    caminhoImagem(caminho, "w780", it->poster, sizeof it->poster);
  }
  if (!it->poster[0]) return 0;
  caminho[0] = 0;
  js_texto(p, fim, "backdrop_path", caminho, sizeof caminho);
  caminhoImagem(caminho, "w1280", it->fundo, sizeof it->fundo);
  snprintf(it->id, sizeof it->id, "tmdb:%ld", id);
  snprintf(it->tipo, sizeof it->tipo, "%s", !strcmp(mt, "tv") ? "series" : "movie");
  snprintf(it->titulo, sizeof it->titulo, "%s", titulo);
  caminho[0] = 0;
  js_texto(p, fim, !strcmp(mt, "tv") ? "first_air_date" : "release_date",
           caminho, sizeof caminho);
  if (strlen(caminho) >= 4) { memcpy(it->ano, caminho, 4); it->ano[4] = 0; }
  return 1;
}

// Uma resposta do discover -> fileira (results[] + total_pages).
static void lerFileira(const char *corpo, const char *mt, const char *rail,
                       TmdbBrowseFileira *f) {
  const char *p;
  int totalPaginas;
  memset(f, 0, sizeof *f);
  snprintf(f->chave, sizeof f->chave, "%s:%s", mt, rail);
  snprintf(f->tipo, sizeof f->tipo, "%s", mt);
  snprintf(f->fileiraTipo, sizeof f->fileiraTipo, "%s", rail);
  f->pagina = 1;
  if (!corpo) return;
  p = js_array(corpo, NULL, "results");
  while (p && f->n < TMB_ITENS_POR_PAGINA) {
    const char *fim = js_fim(p);
    if (lerItem(p, fim, mt, &f->itens[f->n])) f->n++;
    p = js_prox(fim);
  }
  totalPaginas = (int)js_num(corpo, js_fim(corpo), "total_pages", 0);
  f->temMais = totalPaginas > 1 && f->n > 0;
}

// --- cabecalho: fetchEntityHeader (fetch-enrichment.js:233-279) --------------

static void lerCabecalho(const char *corpo, const char *kind,
                         TmdbBrowseCabeca *cab) {
  char caminho[160] = "", cod[8];
  const char *p, *fim;
  memset(cab, 0, sizeof *cab);
  snprintf(cab->tipo, sizeof cab->tipo, "%s", kind);
  js_texto(corpo, NULL, "name", cab->nome, sizeof cab->nome);
  js_texto(corpo, NULL, "headquarters", cab->secundario, sizeof cab->secundario);
  if (!strcmp(kind, "company"))
    js_texto(corpo, NULL, "description", cab->descricao, sizeof cab->descricao);
  // origin_country: array de strings -> "US, GB" (join(", ") da oficial).
  p = js_array(corpo, NULL, "origin_country");
  while (p) {
    fim = js_fim(p);
    cod[0] = 0;
    if (js_cadeia(p, cod, sizeof cod) && cod[0] && cab->pais[0] + 3 < sizeof cab->pais) {
      if (cab->pais[0]) snprintf(cab->pais + strlen(cab->pais),
                                 sizeof cab->pais - strlen(cab->pais), ", %s", cod);
      else snprintf(cab->pais, sizeof cab->pais, "%s", cod);
    }
    p = js_prox(fim);
  }
  caminho[0] = 0;
  js_texto(corpo, NULL, "logo_path", caminho, sizeof caminho);
  caminhoImagem(caminho, "w500", cab->logo, sizeof cab->logo);
}

// fallbackEntityHeader (helpers-03:198-209): nome conhecido ou "Unknown".
static void cabecalhoReserva(const char *kind, const char *nome,
                             TmdbBrowseCabeca *cab) {
  memset(cab, 0, sizeof *cab);
  snprintf(cab->tipo, sizeof cab->tipo, "%s", kind);
  snprintf(cab->nome, sizeof cab->nome, "%s", nome[0] ? nome : "Unknown");
}

static void mensagemFalha(const TmdbBrowseParams *p, char *dst, size_t n) {
  snprintf(dst, n, i18n("Could not load %s"),
           p->nome[0] ? p->nome : p->tipoEntidade);
}

// --- fio do retrato inicial: fetchEntityBrowse (fetch-enrichment.js:180-231) -

static void *buscar(void *arg) {
  unsigned minhaGeracao = (unsigned)(size_t)arg;
  TmdbBrowseCabeca cab;
  TmdbBrowseFileira fs[NV_TMB_FILEIRAS_MAX];
  char mts[2][8];
  int nFs = 0, nMt, m, r, temCab;
  static const char *RAILS[] = { "popular", "top_rated", "recent" };

  pthread_mutex_lock(&trava);
  TmdbBrowseParams p = pars;
  pthread_mutex_unlock(&trava);

  // Sem chave nao ha endpoint: mesmo caminho da oficial, cujo
  // fetchEntityBrowse devolve null sem apiKey e a tela cai no renderError.
  if (!desc_chave_tmdb() || !desc_chave_tmdb()[0]) {
    pthread_mutex_lock(&trava);
    if (minhaGeracao == geracao) {
      mensagemFalha(&p, msgFalha, sizeof msgFalha);
      falhaFlag = 1;
    }
    pthread_mutex_unlock(&trava);
    return NULL;
  }

  // Header: /company/{id} ou /network/{id}, sem language (oficial). Falhou e
  // ha nome conhecido -> fallbackEntityHeader; falhou sem nome -> sem cabecalho.
  {
    char url[300], *corpo;
    snprintf(url, sizeof url, "%s/%s/%s?api_key=%s", TMB_TMDB,
             p.tipoEntidade, p.idEntidade, desc_chave_tmdb());
    corpo = rede_baixar(url, 20);
    temCab = 0;
    if (corpo) {
      lerCabecalho(corpo, p.tipoEntidade, &cab);
      free(corpo);
      temCab = cab.nome[0] != 0;
    }
    if (!temCab && p.nome[0]) {
      cabecalhoReserva(p.tipoEntidade, p.nome, &cab);
      temCab = 1;
    }
  }

  nMt = ordemMidia(p.tipoEntidade, p.fonte, mts);
  for (m = 0; m < nMt && nFs < NV_TMB_FILEIRAS_MAX; m++) {
    for (r = 0; r < 3 && nFs < NV_TMB_FILEIRAS_MAX; r++) {
      char url[800], *corpo;
      TmdbBrowseFileira f;
      montarUrlFileira(p.tipoEntidade, atol(p.idEntidade), mts[m], RAILS[r], 1,
                       url, sizeof url);
      corpo = rede_baixar(url, 20);
      lerFileira(corpo, mts[m], RAILS[r], &f);
      free(corpo);
      if (f.n > 0) fs[nFs++] = f;   // fileira vazia sai, como na oficial
    }
  }

  pthread_mutex_lock(&trava);
  if (minhaGeracao != geracao) { pthread_mutex_unlock(&trava); return NULL; }
  if (!temCab && nFs == 0) {
    // !header && !rails.length -> null -> renderError nomeado.
    mensagemFalha(&p, msgFalha, sizeof msgFalha);
    falhaFlag = 1;
  } else {
    cabPronto = cab;
    memcpy(fsPronto, fs, sizeof fs);
    nFsPronto = nFs;
    prontoFlag = 1;
  }
  pthread_mutex_unlock(&trava);
  return NULL;
}

// --- fio de paginacao: fetchEntityRailPage com page = pedida -----------------

static void *buscarPaginaFio(void *arg) {
  unsigned minhaGeracao = (unsigned)(size_t)arg;
  char chave[64], mt[8] = "", rail[24] = "", url[800], *corpo;
  char *doisPontos;
  long id;
  int pagina;
  TmdbBrowseFileira f;
  TmdbBrowseParams p;

  pthread_mutex_lock(&trava);
  snprintf(chave, sizeof chave, "%s", pagChave);
  pagina = pagPagina;
  p = pars;
  pthread_mutex_unlock(&trava);

  doisPontos = strchr(chave, ':');
  if (!doisPontos || !doisPontos[1]) return NULL;
  snprintf(mt, sizeof mt, "%.*s", (int)(doisPontos - chave), chave);
  snprintf(rail, sizeof rail, "%s", doisPontos + 1);
  id = atol(p.idEntidade);
  if (id <= 0 || !mt[0] || !rail[0]) return NULL;

  montarUrlFileira(p.tipoEntidade, id, mt, rail, pagina, url, sizeof url);
  corpo = rede_baixar(url, 20);
  lerFileira(corpo, mt, rail, &f);
  free(corpo);
  f.pagina = pagina;

  pthread_mutex_lock(&trava);
  if (minhaGeracao != geracao) { pthread_mutex_unlock(&trava); return NULL; }
  snprintf(pagChave, sizeof pagChave, "%s", chave);
  pagFileira = f;
  pagProntoFlag = 1;
  pthread_mutex_unlock(&trava);
  return NULL;
}

// --- ciclo -------------------------------------------------------------------

static void lancar(void *(*corpo)(void *), unsigned ger) {
  pthread_t t;
  if (pthread_create(&t, NULL, corpo, (void *)(size_t)ger) == 0) pthread_detach(t);
}

void tmdb_browse_router_abrir(const TmdbBrowseParams *p) {
  pthread_mutex_lock(&trava);
  geracao++;
  prontoFlag = falhaFlag = pagProntoFlag = 0;
  nFsPronto = 0;
  if (p) pars = *p;
  detalheOrigem = detail_aberto() ? detail_indice() : -1;
  pthread_mutex_unlock(&trava);
  tmdb_browse_abrir(p);
  // normalizeEntityId rejects malformed route ids before load(). A direct
  // invalid deep link is already in the official error state and must not
  // launch a discover request for id 0.
  if (tmdb_browse_estado() != TMB_CARREGANDO) return;
  // Um fio por abertura: o resultado de uma abertura anterior morre pela
  // geracao, e o fio dela simplesmente termina sem publicar.
  lancar(buscar, geracao);
}

int tmdb_browse_router_no_topo(void) {
  if (!tmdb_browse_aberto()) return 0;
  if (detalheOrigem < 0) return !detail_aberto();
  return !detail_aberto() || detail_indice() == detalheOrigem;
}

void tmdb_browse_router_fechar(void) {
  pthread_mutex_lock(&trava);
  geracao++;                    // resultado tarde nao publica (loadToken)
  prontoFlag = falhaFlag = pagProntoFlag = 0;
  detalheOrigem = -1;
  pthread_mutex_unlock(&trava);
  tmdb_browse_fechar();
}

static void hidratarVistos(TmdbBrowseFileira *fs, int n) {
  for (int f = 0; fs && f < n; f++)
    for (int i = 0; i < fs[f].n; i++) {
      TmdbBrowseItem *it = &fs[f].itens[i];
      int visto = cat_historico_estado_id(it->id, it->tipo);
      if (visto >= 0) it->visto = visto;
    }
}

void tmdb_browse_router_atualizar(float dt, unsigned agora) {
  char chavePg[64];
  TmdbBrowseFileira pg;
  TmdbBrowseCabeca cab;
  TmdbBrowseFileira fs[NV_TMB_FILEIRAS_MAX];
  int nFs = 0, temCab = 0, temFalha = 0, temPagina = 0;
  char falha[160];

  tmdb_browse_atualizar(dt, agora);
  if (!tmdb_browse_aberto()) return;

  pthread_mutex_lock(&trava);
  if (prontoFlag) {
    prontoFlag = 0;
    cab = cabPronto; temCab = 1;
    memcpy(fs, fsPronto, sizeof fs);
    nFs = nFsPronto;
  }
  if (falhaFlag) { falhaFlag = 0; snprintf(falha, sizeof falha, "%s", msgFalha); temFalha = 1; }
  if (pagProntoFlag) {
    pagProntoFlag = 0;
    snprintf(chavePg, sizeof chavePg, "%s", pagChave);
    pg = pagFileira;
    temPagina = 1;
  }
  pthread_mutex_unlock(&trava);
  if (temFalha) tmdb_browse_erro_carregar(falha);
  else if (temCab) {
    hidratarVistos(fs, nFs);
    tmdb_browse_receber_dados(&cab, fs, nFs);
  }
  if (temPagina) {
    hidratarVistos(&pg, 1);
    tmdb_browse_receber_pagina(chavePg, &pg);
  }

  // The official retry action calls load() again. Invalidate any late response
  // from the failed attempt and start a fresh fetch with the same route params.
  if (tmdb_browse_pediu_retry()) {
    unsigned novaGeracao;
    pthread_mutex_lock(&trava);
    novaGeracao = ++geracao;
    prontoFlag = falhaFlag = pagProntoFlag = 0;
    pthread_mutex_unlock(&trava);
    lancar(buscar, novaGeracao);
  }

  // Pedidos da tela, na ordem do roteador oficial.
  if (tmdb_browse_quer_sair()) { tmdb_browse_router_fechar(); return; }
  {
    char id[48], tipo[16];
    if (tmdb_browse_pediu_detalhe(id, sizeof id, tipo, sizeof tipo)) {
      long tmdb = id[0] == 't' && !strncmp(id, "tmdb:", 5) ? atol(id + 5) : 0;
      // openDetailFromNode: quem abre a pagina e o funil do roteador, igual ao
      // OK num credito da filmografia (desc_pedir_titulo_semente em detail.c).
      if (tmdb > 0) desc_pedir_titulo_tmdb(tmdb, tipo);
    }
  }
  {
    char chave[64];
    int pagina;
    if (tmdb_browse_pediu_pagina(chave, sizeof chave, &pagina)) {
      pthread_mutex_lock(&trava);
      snprintf(pagChave, sizeof pagChave, "%s", chave);
      pagPagina = pagina;
      pthread_mutex_unlock(&trava);
      lancar(buscarPaginaFio, geracao);
    }
  }
  {
    char id[48];
    TmdbBrowseItem item;
    int salvo;
    if (tmdb_browse_pediu_biblioteca(id, sizeof id, &item, &salvo)) {
      CatItem ci;
      memset(&ci, 0, sizeof ci);
      snprintf(ci.imdb, sizeof ci.imdb, "%s", item.id[0] ? item.id : id);
      snprintf(ci.tipo, sizeof ci.tipo, "%s", item.tipo[0] ? item.tipo : "movie");
      snprintf(ci.titulo, sizeof ci.titulo, "%s", item.titulo[0] ? item.titulo : "Untitled");
      snprintf(ci.poster, sizeof ci.poster, "%s", item.poster);
      snprintf(ci.backdrop, sizeof ci.backdrop, "%s", item.fundo);
      snprintf(ci.meta, sizeof ci.meta, "%s", item.ano);
      if (!strncmp(ci.imdb, "tmdb:", 5)) ci.tmdb = atol(ci.imdb + 5);
      // salvos_definir accepts stable tmdb:<id> keys, writes the local list,
      // and runs the existing account hook when one is configured.
      salvos_definir(&ci, salvo);
    }
  }
  {
    char id[48], tipo[16];
    int visto;
    if (tmdb_browse_pediu_assistido(id, sizeof id, tipo, sizeof tipo, &visto)) {
      // Provider services accept IMDb identifiers only. Persist TMDB ids in
      // the account journal and honor the account-history preference without
      // sending this namespaced id to Trakt or Simkl.
      int destinos = visto_destinos() & VISTO_CONTA;
      long long ms = contapend_gesto(id, tipo, NULL, 0, visto, destinos, NULL, 0);
      cat_historico_definir_id(id, tipo, visto);
      if (ms) contapend_chutar();
    }
  }
}
#endif /* NV_TPK_NUVIO_HOME */
