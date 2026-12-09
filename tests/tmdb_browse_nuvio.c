// Checkpoint 21: a rota "TMDB Entity Browse" pelo ponto de entrada normal.
//   Parte B (entrada): OK no logo da produtora/rede na pagina do titulo pede
//   o browse (flag on) ou abre a pasta sintetica do vertudo (flag off).
//   Parte A (rota): o roteador busca o retrato num fio de fundo, publica na
//   tela, paginacao por fileira, OK abre o titulo e Voltar devolve a pagina
//   do titulo com o foco dela intacto. Estados vazio e erro com fixture.
// Fonte oficial da rota e dos textos:
//   router.js:316-327 (navegacao com entityKind/entityId/sourceType)
//   metaDetailsScreenMethods-16-render-comments-section.js:458-476 (cartao
//   detail-company-card, data-action openTmdbEntity)
//   metaDetailsScreenMethods-08-render-external-ratings-row.js:64-74
//   tmdbEntityBrowseScreenMethods-01 (mount/load/renderLoading/renderError)
//   tmdbMetadataServiceMethods-01-fetch-enrichment.js:180-259
#define main detail_layout_base_main
// Fixtures da fileira "Redes e estudos" que a Parte B usa como entrada.
#define extras_n_estudios   fx_n_estudios
#define extras_estudio_tmdb fx_estudio_tmdb
#define extras_estudio_rede fx_estudio_rede
#define extras_estudio_nome fx_estudio_nome
#define extras_estudio_logo fx_estudio_logo
#include "detail_layout.c"
#undef main
#undef extras_n_estudios
#undef extras_estudio_tmdb
#undef extras_estudio_rede
#undef extras_estudio_nome
#undef extras_estudio_logo
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "vertudo.h"
#ifdef NV_TPK_NUVIO_HOME
#include "contapend.h"
#include "idioma.h"
#include "visto.h"
#include "../src/tmdb_browse_router.h"
#endif

// --- fixtures das fileiras de estudios ---------------------------------------

static const char *EST_NOME[] = { "Estudio Oito", "Rede Nove" };
int fx_n_estudios(void) { return 2; }
const char *fx_estudio_nome(int i) { return EST_NOME[i % 2]; }
const char *fx_estudio_logo(int i) { (void)i; return ""; }
long fx_estudio_tmdb(int i) { return i == 0 ? 8 : 9; }
int fx_estudio_rede(int i) { return i == 1; }

#ifdef NV_TPK_NUVIO_HOME
// --- fixtures da rede para o roteador (rede_baixar renomeado na compilacao) --

// cenario: 0 = sucesso, 1 = descoberta vazia, 2 = rede toda falha.
static int cenario;
static char capUrl[1024];
static int fxRequests;

char *fx_rede(const char *u, int t) {
  (void)t;
  fxRequests++;
  snprintf(capUrl, sizeof capUrl, "%s", u ? u : "");
  if (cenario == 2) return NULL;
  if (strstr(u, "/company/")) {
    static char cab[256];
    snprintf(cab, sizeof cab,
             "{\"id\":8,\"name\":\"Estudio Oito\",\"origin_country\":[\"US\",\"GB\"],"
             "\"headquarters\":\"LA\",\"description\":\"desc\",\"logo_path\":\"/logo.png\"}");
    return strdup(cab);
  }
  if (strstr(u, "/network/9"))
    return strdup("{\"id\":9,\"name\":\"Rede Nove\",\"origin_country\":[\"US\"],"
                  "\"headquarters\":\"NY\",\"logo_path\":\"/network.png\"}");
  if (strstr(u, "/discover/movie")) {
    if (cenario == 1) return strdup("{\"page\":1,\"results\":[],\"total_pages\":1}");
    static char corpo[4096];
    char itens[3600] = "";
    int primeira = strstr(u, "page=1") != NULL;
    int i, n = primeira ? 20 : 2;
    for (i = 0; i < n; i++)
      snprintf(itens + strlen(itens), sizeof itens - strlen(itens),
               "{\"id\":%d,\"title\":\"Filme %d\",\"poster_path\":\"/p%d.jpg\","
               "\"backdrop_path\":\"/b%d.jpg\",\"release_date\":\"2020-0%d-01\"},",
               100 + i, i, i, i, i % 9 + 1);
    itens[strlen(itens) - 1] = 0;
    snprintf(corpo, sizeof corpo, "{\"page\":%d,\"results\":[%s],\"total_pages\":2}",
             primeira ? 1 : 2, itens);
    return strdup(corpo);
  }
  if (strstr(u, "/discover/tv")) {
    if (cenario == 1) return strdup("{\"page\":1,\"results\":[],\"total_pages\":1}");
    return strdup("{\"page\":1,\"results\":[{\"id\":501,\"name\":\"Serie Cinco\","
                  "\"poster_path\":\"/p5.jpg\",\"first_air_date\":\"2019-03-04\"}],"
                  "\"total_pages\":1}");
  }
  return NULL;
}
static long capTmdb;
static char capTipo[16];
static char fxSalvoId[48];
static int fxSalvo;
static char fxWatchedId[48], fxWatchedTipo[16], fxHistId[48], fxHistTipo[16];
static int fxWatchedState, fxWatchedCalls, fxChutarCalls, fxHistKnown;
int fx_salvos_tem(const char *id) {
  return fxSalvo && id && !strcmp(id, fxSalvoId);
}
int fx_salvos_definir(const CatItem *ci, int salvo) {
  if (!ci) return 0;
  snprintf(fxSalvoId, sizeof fxSalvoId, "%s", ci->imdb);
  fxSalvo = !!salvo;
  return 1;
}
int fx_visto_destinos(void) { return VISTO_TRAKT | VISTO_SIMKL | VISTO_CONTA; }
long long fx_contapend_gesto(const char *id, const char *tipo, const VistoPar *pares,
                             int n, int visto, int destinos, const int *temporadas, int nt) {
  assert(id && tipo && !pares && n == 0 && !temporadas && nt == 0);
  assert(destinos == VISTO_CONTA);
  snprintf(fxWatchedId, sizeof fxWatchedId, "%s", id);
  snprintf(fxWatchedTipo, sizeof fxWatchedTipo, "%s", tipo);
  fxWatchedState = !!visto;
  fxWatchedCalls++;
  return 1;
}
void fx_contapend_chutar(void) { fxChutarCalls++; }
void fx_cat_historico_definir_id(const char *id, const char *tipo, int visto) {
  snprintf(fxHistId, sizeof fxHistId, "%s", id ? id : "");
  snprintf(fxHistTipo, sizeof fxHistTipo, "%s", tipo ? tipo : "");
  fxHistKnown = 1;
  fxWatchedState = !!visto;
}
int fx_cat_historico_estado_id(const char *id, const char *tipo) {
  return fxHistKnown && !strcmp(id, fxHistId) && !strcmp(tipo, fxHistTipo)
      ? fxWatchedState : -1;
}
void fx_cap_tmdb(long tmdb, const char *tipo) {
  capTmdb = tmdb;
  snprintf(capTipo, sizeof capTipo, "%s", tipo ? tipo : "");
}
const char *fx_chave(void) { return "k"; }
const char *fx_idioma(void) { return "pt-BR"; }

static void esperarEstado(int estadoAlvo) {
  for (int i = 0; i < 3000; i++) {
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
    if (tmdb_browse_aberto() && tmdb_browse_estado() == estadoAlvo) return;
    SDL_Delay(1);
  }
  fprintf(stderr, "tmdb_browse: expected=%d actual=%d open=%d error=%s requests=%d last=%s key=%s\n",
          estadoAlvo, tmdb_browse_estado(), tmdb_browse_aberto(),
          tmdb_browse_erro_texto(), fxRequests, capUrl, fx_chave());
  assert(!"tmdb_browse: estado esperado nao chegou");
}

static void abrirEntidade(const char *kind, long id, const char *fonte,
                          const char *nome) {
  TmdbBrowseParams p;
  memset(&p, 0, sizeof p);
  snprintf(p.tipoEntidade, sizeof p.tipoEntidade, "%s", kind);
  snprintf(p.idEntidade, sizeof p.idEntidade, "%ld", id);
  snprintf(p.fonte, sizeof p.fonte, "%s", fonte);
  snprintf(p.nome, sizeof p.nome, "%s", nome);
  tmdb_browse_router_abrir(&p);
}

static void abrirMenuPosterAtual(void) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
  tmdb_browse_evento(&e);
  SDL_Delay(NV_TMB_HOLD_MS + 5);
  tmdb_browse_atualizar(0.016f, SDL_GetTicks());
  assert(tmdb_browse_menu_aberto());
  e.type = SDL_KEYUP; tmdb_browse_evento(&e);
}

static void selecionarAssistidoAtual(void) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_DOWN; tmdb_browse_evento(&e);
  tmdb_browse_evento(&e);
  e.key.keysym.sym = SDLK_RETURN; tmdb_browse_evento(&e);
  e.type = SDL_KEYUP; tmdb_browse_evento(&e);
  tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
}
#endif

int main(void) {
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  CatItem c;
  HomeItem it;
  memset(&c, 0, sizeof c);
  memset(&it, 0, sizeof it);
  snprintf(c.titulo, sizeof c.titulo, "Sample title 01");
  snprintf(c.tipo, sizeof c.tipo, "movie");
  snprintf(c.origem, sizeof c.origem, "home-test-preview");
  cat_definir_tudo(&c, 1, NULL, 0);
  it.indice = 0;
  it.rect = (GfxRect){96, 720, 212, 318};
  detail_abrir(&it);
  assert(aberto && !saindo && nivel == 0);

  // --- Parte B: OK no logo da produtora abre a rota da entidade --------------
  // Nivel 1: as fileiras de secao so tratam OK fora da fileira de botoes
  // (detail.c:3221 trata o nivel 0 antes da cadeia de secoes).
  nivel = 1;
  foco.fileira = SEC_ESTUDIOS;
  foco.coluna = 0;
  // SDL_GetTicks() pode ainda ser 0 logo apos SDL_Init: okDesceEm = 0 significa
  // "nao pressionei" no KEYUP (detail.c:3184), entao arma o carimbo a mao.
  okDesceEm = SDL_GetTicks() ? SDL_GetTicks() : 1;
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    detail_evento(&e);
    SDL_Delay(2);
    e.type = SDL_KEYUP; detail_evento(&e); }

#ifdef NV_TPK_NUVIO_HOME
  // flag on: a pagina fica viva e a pendencia carrega kind/id/fonte/nome —
  // os mesmos campos do Router.navigate oficial (router.js:316-327).
  assert(aberto && !saindo && !vertudo_aberta());
  { char kind[16], id[24], fonte[16], nome[96];
    assert(detail_pediu_entidade(kind, sizeof kind, id, sizeof id,
                                 fonte, sizeof fonte, nome, sizeof nome));
    assert(!strcmp(kind, "company") && !strcmp(id, "8") &&
           !strcmp(fonte, "movie") && !strcmp(nome, "Estudio Oito")); }

  // --- Parte A: a rota completa pelo mesmo caminho que app.c consome ---------
  cenario = 0;
  // Use a fresh key so this exercises an empty fetch, not same-route hydration.
  abrirEntidade("company", 80, "movie", "Estudio Oito");
  assert(tmdb_browse_aberto());
  assert(tmdb_browse_router_no_topo());
  assert(detail_aberto() && foco.fileira == SEC_ESTUDIOS);
  // Go to details pushes that route over Browse; Back to its source restores
  // Browse as the top route, while keeping the underlying Browse screen alive.
  { int origem = idx;
    idx = origem + 1;
    assert(!tmdb_browse_router_no_topo());
    idx = origem;
    assert(tmdb_browse_router_no_topo()); }
  esperarEstado(TMB_PRONTO);
  // fileiras de filme (3) + serie (3); cada discover/tv retorna o item fixture.
  // A oficial descarta fileiras vazias e pede os dois tipos para company/movie.
  if (tmdb_browse_n_fileiras() != 6) {
    fprintf(stderr, "tmdb_browse: rails=%d requests=%d last=%s\n",
            tmdb_browse_n_fileiras(), fxRequests, capUrl);
    for (int f = 0; f < tmdb_browse_n_fileiras(); f++)
      fprintf(stderr, "tmdb_browse: rail[%d] count=%d\n",
              f, tmdb_browse_fileira_n(f));
  }
  assert(tmdb_browse_n_fileiras() == 6);
  assert(tmdb_browse_fileira_n(0) == 20);
  assert(tmdb_browse_foco_fileira() == 0 && tmdb_browse_foco_coluna() == 0);
  assert(!strcmp(tmdb_browse_item_titulo(0, 0), "Filme 0"));
  assert(!strcmp(tmdb_browse_hero_titulo(), "Estudio Oito"));

  // Paginacao: foco perto do fim arma o loadMoreRail da fileira e a pagina 2
  // entra por merge, com o foco onde estava.
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN;
    for (int i = 0; i < 19; i++) { e.key.keysym.sym = SDLK_RIGHT; tmdb_browse_evento(&e); }
    assert(tmdb_browse_foco_coluna() == 19); }
  for (int i = 0; i < 3000; i++) {
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
    if (tmdb_browse_fileira_n(0) >= 22) break;
    SDL_Delay(1);
  }
  assert(tmdb_browse_fileira_n(0) == 22);
  assert(tmdb_browse_foco_coluna() == 19);

  // A 650ms OK hold opens the per-poster actions; Back dismisses only that
  // dialog and preserves the browse route underneath.
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    tmdb_browse_evento(&e);
    SDL_Delay(NV_TMB_HOLD_MS + 5);
    tmdb_browse_atualizar(0.016f, SDL_GetTicks());
    assert(tmdb_browse_menu_aberto() && tmdb_browse_menu_n() == 3);
    assert(!strcmp(tmdb_browse_menu_titulo(), "Filme 19"));
    e.key.keysym.sym = SDLK_AC_BACK; tmdb_browse_evento(&e);
    assert(!tmdb_browse_menu_aberto() && tmdb_browse_aberto()); }

  // Library actions carry the TMDB row to the existing local saved-items API.
  // Exercise add/remove without letting the test touch the real user data file.
  { SDL_Event e = {0}; const char *addLabel, *removeLabel;
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    tmdb_browse_evento(&e);
    SDL_Delay(NV_TMB_HOLD_MS + 5);
    tmdb_browse_atualizar(0.016f, SDL_GetTicks());
    e.type = SDL_KEYUP; tmdb_browse_evento(&e); // release the long-hold OK
    assert(tmdb_browse_menu_aberto());
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_DOWN; tmdb_browse_evento(&e);
    addLabel = tmdb_browse_menu_rotulo(1);
    e.key.keysym.sym = SDLK_RETURN; tmdb_browse_evento(&e);
    e.type = SDL_KEYUP; tmdb_browse_evento(&e);
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
    assert(fxSalvo && !strcmp(fxSalvoId, "tmdb:119"));

    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN; tmdb_browse_evento(&e);
    SDL_Delay(NV_TMB_HOLD_MS + 5);
    tmdb_browse_atualizar(0.016f, SDL_GetTicks());
    e.type = SDL_KEYUP; tmdb_browse_evento(&e);
    assert(tmdb_browse_menu_aberto());
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_DOWN; tmdb_browse_evento(&e);
    removeLabel = tmdb_browse_menu_rotulo(1);
    assert(addLabel && removeLabel && strcmp(addLabel, removeLabel));
    e.key.keysym.sym = SDLK_RETURN; tmdb_browse_evento(&e);
    e.type = SDL_KEYUP; tmdb_browse_evento(&e);
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
    assert(!fxSalvo && !strcmp(fxSalvoId, "tmdb:119"));
  }

  // The watched action reaches the durable journal with the full TMDB key,
  // media type and desired state. Reloading the same entity hydrates that
  // state so the next action is "Mark as unwatched", then persists the unset.
  abrirMenuPosterAtual();
  selecionarAssistidoAtual();
  assert(fxWatchedCalls == 1 && fxChutarCalls == 1);
  assert(!strcmp(fxWatchedId, "tmdb:119") && !strcmp(fxWatchedTipo, "movie") &&
         fxWatchedState == 1);
  assert(fxHistKnown && !strcmp(fxHistId, "tmdb:119") &&
         !strcmp(fxHistTipo, "movie") && fxWatchedState == 1);
  tmdb_browse_router_fechar();
  abrirEntidade("company", 80, "movie", "Estudio Oito");
  esperarEstado(TMB_PRONTO);
  assert(tmdb_browse_foco_coluna() == 19);
  abrirMenuPosterAtual();
  assert(!strcmp(tmdb_browse_menu_titulo(), "Filme 19"));
  assert(!strcmp(tmdb_browse_menu_rotulo(2), i18n("Mark as unwatched")));
  selecionarAssistidoAtual();
  assert(fxWatchedCalls == 2 && fxChutarCalls == 2);
  assert(!strcmp(fxWatchedId, "tmdb:119") && fxWatchedState == 0);
  assert(fxHistKnown && fxWatchedState == 0);

  // OK no cartaz abre o titulo pelo funil do roteador (desc_pedir_titulo_tmdb
  // capturado): o mesmo destino do openDetailFromNode oficial.
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    tmdb_browse_evento(&e);
    SDL_Delay(2);
    e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_RETURN; tmdb_browse_evento(&e); }
  for (int i = 0; i < 60 && !capTmdb; i++)
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
  assert(capTmdb == 119 && !strcmp(capTipo, "movie"));
  assert(tmdb_browse_aberto());   // quem fecha e o roteador, nao o pedido

  // Voltar: a tela arma quer_sair, o roteador fecha e a pagina do titulo
  // continua viva com o foco de onde saiu.
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK;
    tmdb_browse_evento(&e); }
  tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
  assert(!tmdb_browse_aberto());
  assert(aberto && !saindo && foco.fileira == SEC_ESTUDIOS);

  // Networks expose TV discovery only and carry the official status/date
  // filters. Exercise all three rails so ordering and the request route cannot
  // regress to company/movie behavior.
  abrirEntidade("network", 9, "movie", "Rede Nove");
  esperarEstado(TMB_PRONTO);
  assert(tmdb_browse_n_fileiras() == 3);
  assert(!strcmp(tmdb_browse_hero_titulo(), "Rede Nove"));
  assert(tmdb_browse_fileira_n(0) == 1);
  assert(strstr(capUrl, "/discover/tv?") && strstr(capUrl, "with_networks=9") &&
         strstr(capUrl, "with_status=0|3|4") && strstr(capUrl, "first_air_date.lte="));
  tmdb_browse_router_fechar();

  // Estado vazio: descoberta sem resultados (com cabecalho) -> TMB_VAZIO.
  tmdb_browse_router_fechar();
  cenario = 1;
  abrirEntidade("company", 8, "movie", "Estudio Oito");
  esperarEstado(TMB_VAZIO);
  tmdb_browse_router_fechar();

  // Estado erro: rede toda falha e sem nome de reserva -> mensagem nomeada.
  cenario = 2;
  abrirEntidade("company", 81, "movie", "");
  esperarEstado(TMB_ERRO);
  assert(tmdb_browse_erro_texto()[0]);
  // OK na tela de erro executa retryLoad, iniciando uma nova requisição em vez
  // de ficar presa no rótulo de carregamento.
  { int antes = fxRequests;
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    tmdb_browse_evento(&e); }
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
  assert(tmdb_browse_estado() == TMB_CARREGANDO);
    esperarEstado(TMB_ERRO);
    assert(fxRequests > antes); }
  tmdb_browse_router_fechar();
  assert(!tmdb_browse_aberto());

  // A malformed route id renders the official error state without making a
  // request for /company/0 or any discover rail.
  { TmdbBrowseParams invalida;
    int antes = fxRequests;
    memset(&invalida, 0, sizeof invalida);
    snprintf(invalida.tipoEntidade, sizeof invalida.tipoEntidade, "company");
    snprintf(invalida.idEntidade, sizeof invalida.idEntidade, "0");
    snprintf(invalida.fonte, sizeof invalida.fonte, "movie");
    snprintf(invalida.nome, sizeof invalida.nome, "Broken route");
    tmdb_browse_router_abrir(&invalida);
    assert(tmdb_browse_estado() == TMB_ERRO);
    tmdb_browse_router_atualizar(0.016f, SDL_GetTicks());
    assert(fxRequests == antes);
    assert(tmdb_browse_erro_texto()[0]);
    tmdb_browse_router_fechar(); }
  puts("21 tmdb entity browse: entry, rails, pagination, OK, Back, states: ok");
#else
  // flag off: o caminho Legacy continua abrindo a pasta sintetica do vertudo
  // (issue #44) e a pendencia da entidade nem existe.
  assert(vertudo_aberta() && saindo);
  puts("21 legacy studio folder: vertudo path unchanged: ok");
#endif
  return 0;
}
