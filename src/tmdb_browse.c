// TELA "TMDB ENTITY BROWSE" (checkpoint 21) — a pagina de uma entidade do TMDB
// (produtora ou emissora), com o hero da entidade e fileiras de titulos. O
// equivalente nativo da rota `tmdbEntityBrowse` oficial:
//   js/ui/screens/tmdb/tmdbEntityBrowseScreen.js            (montagem/render)
//   tmdbEntityBrowseScreenMethods-01-...-get-route-state-key.js
//   tmdbEntityBrowseScreenMethods-02-...-bind-shell-events.js
//   tmdbEntityBrowseScreenMethods-03-...-open-poster-options-menu.js
//
// CONTA-OPCIONAL: a tela nao pede conta; quem manda os dados e o roteador
// (app.c), que busca o retrato (fetchEntityBrowse) e publica aqui com
// tmdb_browse_receber_dados, como o TmdbMetadataService publica `data` na web.
// Voltar devolve a pagina do titulo: a tela arma quer_sair e o roteador
// restitui o detalhe — o foco do detalhe e dele, nao desta tela.
//
// ESTRUTURA COPIADA DA OFICIAL, sem fileiras inventadas:
//   hero (eyebrow/logo/titulo/meta/descricao) + fileiras "Tipo • Rail"
//   (popular/top_rated/recent, movie/tv), o menu de opcoes do cartaz (OK
//   segurado 650ms — POSTER_HOLD_DELAY_MS) com "Go to details", alternar
//   biblioteca e alternar assistido, e paginacao por fileira (hasMore).
//
// SO D-PAD, como na TV. A rolagem segue o syncFocusedCardScroll: fileira
// horizontal com folga de 26px; o shell vertical mantem o hero visivel quando
// o foco esta na primeira fileira e mantem o titulo da fileira visivel nas
// outras (topPadding 36, bottomPadding 56). O foco de cada fileira e LOCAL
// (focusRestorer por fileira): fileira nunca visitada comeca no item 0.
#ifdef NV_TPK_NUVIO_HOME
#include "tmdb_browse.h"
#include "gfx.h"
#include "text.h"
#include "idioma.h"
#include "salvos.h"
#include "anim.h"
#include "ajustes.h"
#include "focoprof.h"
#include "tex_cache.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// --- helpers das oficiais (01) --------------------------------------------------

// normalizeEntityKind: so "network" escapa de "company".
static void normalizarTipoEntidade(const char *v, char *dst, size_t n) {
  snprintf(dst, n, "%s", v && !strcmp(v, "network") ? "network" : "company");
}

// normalizeEntityId: so digitos, e maiores que zero.
static void normalizarId(const char *v, char *dst, size_t n) {
  size_t i, len = v ? strlen(v) : 0;
  if (!len || len >= n) { dst[0] = 0; return; }
  for (i = 0; i < len; i++)
    if (v[i] < '0' || v[i] > '9') { dst[0] = 0; return; }
  if (v[0] == '0') { dst[0] = 0; return; }    // Number(normalized) > 0
  // Callers normalize the route fields in place. snprintf with overlapping
  // source/destination is undefined and may clear a valid id on glibc.
  memmove(dst, v, len + 1);
}

// normalizeSourceType: so "movie" escapa de "tv".
static void normalizarFonte(const char *v, char *dst, size_t n) {
  snprintf(dst, n, "%s", v && !strcmp(v, "movie") ? "movie" : "tv");
}

// getRouteStateKey: `tmdbEntityBrowse:<kind>:<id>:<sourceType>`; id invalido
// devolve "" (a oficial devolve null).
static void chaveEstado(const char *kind, const char *id, const char *fonte,
                        char *dst, size_t n) {
  if (!id[0]) { dst[0] = 0; return; }
  snprintf(dst, n, "tmdbEntityBrowse:%s:%s:%s", kind, id, fonte);
}

static const char *rotuloFonte(const char *mediaType) {
  return i18n(mediaType && !strcmp(mediaType, "tv") ? "Series" : "Movie");
}

static const char *rotuloFileiraTipo(const char *railType) {
  if (railType && !strcmp(railType, "top_rated")) return i18n("Top Rated");
  if (railType && !strcmp(railType, "recent"))    return i18n("Recent");
  return i18n("Popular");
}

static const char *rotuloEntidade(const char *kind) {
  return i18n(kind && !strcmp(kind, "network") ? "Network" : "Production Company");
}

// --- estado ---------------------------------------------------------------------

static TmdbBrowseParams pars;
static int aberto, sair;
static int estado;
static char erro[128];
static char chave[96];
static TmdbBrowseCabeca cab;
static TmdbBrowseFileira fs[NV_TMB_FILEIRAS_MAX];
static int nFs, temDados;
static char dadosChave[96];     // a chave dos dados publicados (hydrate check)

static int focoF, focoI;
static int memorizado[NV_TMB_FILEIRAS_MAX];  // railFocusIndexByKey
static int visitada[NV_TMB_FILEIRAS_MAX];    // a oficial so guarda indice de fileira visitada
static float scrollY;                        // shell.scrollTop
static float rolar[NV_TMB_FILEIRAS_MAX];     // track.scrollLeft por fileira
static int pendRestaurar;                    // pendingRestoreFocus

// Menu de opcoes do cartaz (PosterOptionsDialogController): a oficial abre um
// dialogo com o titulo do titulo, "Title actions" e as opcoes de
// getPosterOptions, na ordem. suppressEnterUntilKeyUp: o OK vale no keyup.
static int menuAberto, menuFoco;
static char menuTitulo[96], menuId[48], menuTipo[16];
static int menuSalvo, menuVisto;
static TmdbBrowseItem menuItem, bibItem;
static int bibSalvo;
enum { MENU_DETALHES = 0, MENU_BIBLIOTECA, MENU_ASSISTIDO, MENU_N };
#define TMB_ACOES_N 3

// Hold do OK no cartaz: keydown arma, o timer no atualizar ou o keyup decide
// entre o menu (>= 650ms) e o detalhe. e->key.repeat nao arma.
static int okPendente, okDisparou;
static unsigned okInicio;
static int menuOkPendente;

// Pedidos para o roteador, armados uma vez e consumidos na leitura.
static char pedId[48], pedTipo[16];
static int pediuDetalheFlag;
static char pedChave[48];
static int pedPagina, pediuPaginaFlag;
static char bibId[48], vistoId[48], vistoTipo[16];
static int vistoEstado;
static int pediuBibFlag, pediuVistoFlag, pediuRetryFlag;

static float tempo, focoT;

// Altura de uma fileira desenhada: titulo (40.8 = 32.64px * 1.25, clamp
// 1.7vw do wide) + margem 14 + track (4 + poster + 16).
#define TMB_RAIL_TIT_H  40.8f
#define TMB_RAIL_ALT    (TMB_RAIL_TIT_H + NV_TMB_RAIL_TIT_MB + NV_TMB_TRACK_PADT + NV_TMB_CARD_H + NV_TMB_TRACK_PADB)
#define TMB_RAILS_Y     (NV_TMB_HERO_ALT + NV_TMB_RAILS_TOPO)
#define TMB_TELA_H      ((float)NV_TELA_H)
#define TMB_TELA_W      ((float)NV_TELA_W)

static const TmdbBrowseItem *itemDe(int f, int i) {
  if (f < 0 || f >= nFs || i < 0 || i >= fs[f].n) return NULL;
  return &fs[f].itens[i];
}

static const TmdbBrowseItem *itemFoco(void) { return itemDe(focoF, focoI); }

// data-item-type = item?.type || (mediaType tv ? "series" : "movie")
static const char *itemTipo(const TmdbBrowseItem *it, int f) {
  if (it->tipo[0]) return it->tipo;
  return !strcmp(fs[f].tipo, "tv") ? "series" : "movie";
}

static void zerarPedidos(void) {
  pediuDetalheFlag = pediuPaginaFlag = pediuBibFlag = pediuVistoFlag = pediuRetryFlag = 0;
  pedId[0] = pedTipo[0] = pedChave[0] = bibId[0] = vistoId[0] = vistoTipo[0] = 0;
  pedPagina = 0;
  vistoEstado = 0;
}

static void carregarMais(int f);   // loadMoreRail (definido abaixo)

// rememberFocusedCard + focusNode: guarda o foco da fileira e, perto do fim,
// puxa a proxima pagina quando a fileira tem mais (index >= n - 4).
static void focar(int f, int i) {
  if (f < 0 || f >= nFs || fs[f].n <= 0) return;
  if (i >= fs[f].n) i = fs[f].n - 1;
  if (i < 0) i = 0;
  focoF = f; focoI = i;
  visitada[f] = 1;
  memorizado[f] = i;
  focoT = 0.0f;
  if (fs[f].temMais && !fs[f].carregando && i >= fs[f].n - 4) carregarMais(f);
}

// --- pedidos ----------------------------------------------------------------------

static void pedirDetalhe(const TmdbBrowseItem *it, int f) {
  if (!it || !it->id[0]) return;   // openDetailFromNode: sem itemId, nao navega
  snprintf(pedId, sizeof pedId, "%s", it->id);
  snprintf(pedTipo, sizeof pedTipo, "%s", itemTipo(it, f));
  pediuDetalheFlag = 1;
}

static void pedirDetalheFoco(void) {
  const TmdbBrowseItem *it = itemFoco();
  if (it) pedirDetalhe(it, focoF);
}

// loadMoreRail (02): pagina seguinte da fileira; uma pedida por vez.
static void carregarMais(int f) {
  if (f < 0 || f >= nFs || !fs[f].temMais || fs[f].carregando) return;
  if (!fs[f].chave[0] || pediuPaginaFlag) return;
  snprintf(pedChave, sizeof pedChave, "%s", fs[f].chave);
  pedPagina = (fs[f].pagina > 0 ? fs[f].pagina : 1) + 1;
  pediuPaginaFlag = 1;
  fs[f].carregando = 1;
}

// --- menu de opcoes do cartaz (03) ------------------------------------------------

static void menuFechar(void) {
  // destroy(): o foco volta ao cartaz que abriu (posterOptionsFocusKey).
  menuAberto = 0;
  okPendente = okDisparou = 0;
  menuOkPendente = 0;
}

static void abrirMenuPara(const TmdbBrowseItem *it, int f) {
  if (!it || !it->id[0]) return;   // posterItemFromNode: sem id, nao abre
  menuItem = *it;
  snprintf(menuTitulo, sizeof menuTitulo, "%s", it->titulo[0] ? it->titulo : "Untitled");
  snprintf(menuId, sizeof menuId, "%s", it->id);
  snprintf(menuTipo, sizeof menuTipo, "%s", itemTipo(it, f));
  menuSalvo = salvos_tem(it->id);
  menuVisto = it->visto;
  menuFoco = 0;
  menuAberto = 1;
}

static void abrirMenuFoco(void) {
  const TmdbBrowseItem *it = itemFoco();
  if (it) abrirMenuPara(it, focoF);
}

static void definirVistoItem(const char *id, int visto) {
  for (int f = 0; f < nFs; f++)
    for (int i = 0; i < fs[f].n; i++)
      if (!strcmp(fs[f].itens[i].id, id)) fs[f].itens[i].visto = !!visto;
}

// activatePosterOption: biblioteca e assistido viram pedidos para o roteador
// persistir; o rotulo local ja troca ("updated") e o dialogo fecha.
static void menuAtivar(int i) {
  switch (i) {
    case MENU_BIBLIOTECA:
      menuSalvo = !menuSalvo;
      bibItem = menuItem;
      bibSalvo = menuSalvo;
      snprintf(bibId, sizeof bibId, "%s", menuId);
      pediuBibFlag = 1;
      break;
    case MENU_ASSISTIDO:
      menuVisto = !menuVisto;
      snprintf(vistoId, sizeof vistoId, "%s", menuId);
      snprintf(vistoTipo, sizeof vistoTipo, "%s", menuTipo);
      vistoEstado = menuVisto;
      definirVistoItem(vistoId, vistoEstado);
      pediuVistoFlag = 1;
      break;
    case MENU_DETALHES:
      // "details": a oficial destruye o dialogo e navega para a pagina do titulo.
      menuFechar();
      pedirDetalheFoco();
      return;
    default: return;
  }
  menuFechar();
}

static const char *menuRotuloDe(int i) {
  switch (i) {
    case MENU_DETALHES:  return i18n("Go to details");
    case MENU_BIBLIOTECA:
      return i18n(menuSalvo ? "Remove from Library" : "Add to Library");
    case MENU_ASSISTIDO:
      return i18n(menuVisto ? "Mark as unwatched" : "Mark as watched");
    default: return "";
  }
}

// --- eventos ----------------------------------------------------------------------

// handleDpad (02). Devolve 1 quando consumiu a seta; na borda esquerda e sem
// fileira alvo a seta e consumida e nada acontece (quem sai por aqui e o
// Voltar, nao a seta).
static int dpad(SDL_Keycode k) {
  if (estado != TMB_PRONTO || nFs <= 0) return 0;
  if (focoF < 0) focar(0, 0);
  if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    int d = k == SDLK_LEFT ? -1 : 1;
    if (focoI + d < 0) return 1;
    if (focoI + d >= fs[focoF].n) { carregarMais(focoF); return 1; }
    focar(focoF, focoI + d);
    return 1;
  }
  if (k == SDLK_UP || k == SDLK_DOWN) {
    int alvo = focoF + (k == SDLK_UP ? -1 : 1);
    if (alvo < 0 || alvo >= nFs) return 1;
    if (fs[alvo].n <= 0) return 1;
    // focusRestorer por fileira: a nunca visitada comeca no item 0 e NAO
    // herda a coluna da fileira de origem.
    focar(alvo, visitada[alvo] ? memorizado[alvo] : 0);
    return 1;
  }
  return 0;
}

void tmdb_browse_evento(const SDL_Event *e) {
  if (!aberto || !e) return;
  if (e->type == SDL_KEYUP) {
    SDL_Keycode ku = e->key.keysym.sym;
    if (ku != SDLK_RETURN && ku != SDLK_KP_ENTER) return;
    if (menuAberto) {
      // NuvioDialog suppressEnterUntilKeyUp: o OK da opcao vale no keyup.
      if (menuOkPendente) { menuOkPendente = 0; menuAtivar(menuFoco); }
      return;
    }
    // completePendingPosterHold: so o keyup do OK decide entre menu e detalhe.
    if (okPendente) {
      unsigned dur = SDL_GetTicks() - okInicio;
      okPendente = 0;
      if (dur >= NV_TMB_HOLD_MS) abrirMenuFoco();
      else pedirDetalheFoco();
    }
    return;
  }
  if (e->type != SDL_KEYDOWN) return;
  SDL_Keycode k = e->key.keysym.sym;
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE || k == SDLK_DELETE) {
    if (e->key.repeat) return;
    // onKeyDown (03): o Voltar primeiro fecha o menu; sem menu, Router.back().
    if (menuAberto) { menuFechar(); return; }
    sair = 1;
    return;
  }
  if (menuAberto) {
    if (k == SDLK_UP)   { if (menuFoco > 0) menuFoco--; }
    else if (k == SDLK_DOWN) { if (menuFoco < TMB_ACOES_N - 1) menuFoco++; }
    else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !e->key.repeat && !menuOkPendente)
      menuOkPendente = 1;          // suppressEnterUntilKeyUp: vale no keyup
    else if (k != SDLK_RETURN && k != SDLK_KP_ENTER) menuOkPendente = 0;
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    if (e->key.repeat) return;
    if (estado == TMB_ERRO) {
      // action "retry": o botao focado recarrega (load()).
      estado = TMB_CARREGANDO;
      erro[0] = 0;
      pediuRetryFlag = 1;
      return;
    }
    if (estado != TMB_PRONTO || nFs <= 0) return;
    if (!okPendente && !okDisparou) {   // startPendingPosterHold
      okPendente = 1;
      okDisparou = 0;
      okInicio = SDL_GetTicks();
    }
    return;
  }
  // Qualquer outra tecla cancela o hold pendente (onKeyDown) e navega.
  okPendente = 0;
  okDisparou = 0;
  dpad(k);
}

// --- ciclo ------------------------------------------------------------------------

void tmdb_browse_abrir(const TmdbBrowseParams *p) {
  char nova[96];
  memset(&pars, 0, sizeof pars);
  if (p) pars = *p;
  normalizarTipoEntidade(pars.tipoEntidade, pars.tipoEntidade, sizeof pars.tipoEntidade);
  normalizarId(pars.idEntidade, pars.idEntidade, sizeof pars.idEntidade);
  normalizarFonte(pars.fonte, pars.fonte, sizeof pars.fonte);
  chaveEstado(pars.tipoEntidade, pars.idEntidade, pars.fonte, nova, sizeof nova);
  snprintf(chave, sizeof chave, "%s", nova);

  zerarPedidos();
  sair = 0;
  okPendente = okDisparou = menuOkPendente = 0;
  menuAberto = 0;
  tempo = 0.0f;
  focoT = 0.0f;
  scrollY = 0.0f;
  for (int f = 0; f < NV_TMB_FILEIRAS_MAX; f++) rolar[f] = 0.0f;

  // hydrateFromRouteState: mesma chave com dados vivos retoma o cartaz em foco;
  // chave nova (ou primeira abertura) recomeca do carregando.
  if (chave[0] && temDados && !strcmp(chave, dadosChave)) {
    pendRestaurar = 1;
    aberto = 1;
    estado = nFs > 0 ? TMB_PRONTO : TMB_VAZIO;
    return;
  }
  temDados = 0;
  dadosChave[0] = 0;
  memset(&cab, 0, sizeof cab);
  memset(fs, 0, sizeof fs);
  nFs = 0;
  focoF = focoI = 0;
  memset(memorizado, 0, sizeof memorizado);
  memset(visitada, 0, sizeof visitada);
  pendRestaurar = 0;
  erro[0] = 0;
  aberto = 1;
  if (!chave[0]) {
    // load(): entityId invalido -> "Could not load %1$s" com o nome ou o
    // rotulo do tipo de entidade.
    snprintf(erro, sizeof erro, i18n("Could not load %s"),
             pars.nome[0] ? pars.nome : rotuloEntidade(pars.tipoEntidade));
    estado = TMB_ERRO;
    return;
  }
  estado = TMB_CARREGANDO;   // renderLoading; o retrato chega por receber_dados
}

void tmdb_browse_fechar(void) {
  // cleanup (03): invalida o token, derruba o dialogo e esconde a tela.
  aberto = 0;
  sair = 0;
  okPendente = okDisparou = menuOkPendente = 0;
  menuAberto = 0;
  zerarPedidos();
  pendRestaurar = 0;
}

void tmdb_browse_receber_dados(const TmdbBrowseCabeca *cabP, const TmdbBrowseFileira *fsP, int n) {
  if (!aberto || estado == TMB_ERRO) return;
  if (n > NV_TMB_FILEIRAS_MAX) n = NV_TMB_FILEIRAS_MAX;
  if (cabP) cab = *cabP;
  else memset(&cab, 0, sizeof cab);
  memset(fs, 0, sizeof fs);
  nFs = 0;
  for (int f = 0; f < n; f++) {
    if (!fsP[f].chave[0]) continue;   // sem chave nao ha foco nem paginacao
    fs[nFs] = fsP[f];
    if (fs[nFs].n > NV_TMB_ITENS_MAX) fs[nFs].n = NV_TMB_ITENS_MAX;
    nFs++;
  }
  temDados = 1;
  snprintf(dadosChave, sizeof dadosChave, "%s", chave);
  erro[0] = 0;
  if (nFs <= 0) {
    // render(): rails vazio -> "No titles found".
    estado = TMB_VAZIO;
    focoF = focoI = 0;
    return;
  }
  estado = TMB_PRONTO;
  if (pendRestaurar) {
    pendRestaurar = 0;
    // restoreFocusedCard: o foco volta ao cartaz guardado (instant).
    if (focoF >= nFs) focoF = nFs - 1;
    if (focoF < 0) focoF = 0;
    if (focoI >= fs[focoF].n) focoI = fs[focoF].n - 1;
    if (focoI < 0) focoI = 0;
    visitada[focoF] = 1;
    memorizado[focoF] = focoI;
    return;
  }
  focar(0, 0);   // setInitialFocus: primeiro cartaz, ja no restorer da fileira 0
}

void tmdb_browse_erro_carregar(const char *mensagem) {
  if (!aberto) return;
  estado = TMB_ERRO;
  snprintf(erro, sizeof erro, "%s", mensagem && mensagem[0] ? mensagem : "Could not load");
}

// Merge da pagina pedida (loadMoreRail): entra na fileira da chave, limpa o
// carregando e o foco fica onde estava — a oficial atualiza so a fileira
// (tmdbEntityBrowseScreenMethods-02: o isLoading e por fileira).
void tmdb_browse_receber_pagina(const char *chave, const TmdbBrowseFileira *f) {
  int i, t;
  if (!aberto || estado != TMB_PRONTO || !chave || !f) return;
  for (i = 0; i < nFs && strcmp(fs[i].chave, chave); i++);
  if (i >= nFs) return;
  fs[i].carregando = 0;
  for (t = 0; t < f->n && fs[i].n < NV_TMB_ITENS_MAX; t++)
    fs[i].itens[fs[i].n++] = f->itens[t];
  fs[i].pagina = f->pagina;
  fs[i].temMais = f->temMais;
}

void tmdb_browse_restaurar(void) {
  // O Voltar do roteador devolveu a esta tela: retomar o cartaz em foco.
  if (aberto && temDados) pendRestaurar = 1;
}

int tmdb_browse_quer_sair(void) { int v = sair; sair = 0; return v; }

int tmdb_browse_pediu_detalhe(char *id, size_t nid, char *tipo, size_t ntip) {
  if (!pediuDetalheFlag) return 0;
  pediuDetalheFlag = 0;
  if (id) snprintf(id, nid, "%s", pedId);
  if (tipo) snprintf(tipo, ntip, "%s", pedTipo);
  return 1;
}

int tmdb_browse_pediu_pagina(char *chaveFora, size_t n, int *pagina) {
  if (!pediuPaginaFlag) return 0;
  pediuPaginaFlag = 0;
  if (chaveFora) snprintf(chaveFora, n, "%s", pedChave);
  if (pagina) *pagina = pedPagina;
  return 1;
}

int tmdb_browse_pediu_biblioteca(char *id, size_t n, TmdbBrowseItem *item,
                                 int *salvo) {
  if (!pediuBibFlag) return 0;
  pediuBibFlag = 0;
  if (id) snprintf(id, n, "%s", bibId);
  if (item) *item = bibItem;
  if (salvo) *salvo = bibSalvo;
  return 1;
}

int tmdb_browse_pediu_assistido(char *id, size_t n, char *tipo, size_t nt,
                                int *visto) {
  if (!pediuVistoFlag) return 0;
  pediuVistoFlag = 0;
  if (id) snprintf(id, n, "%s", vistoId);
  if (tipo) snprintf(tipo, nt, "%s", vistoTipo);
  if (visto) *visto = vistoEstado;
  return 1;
}

int tmdb_browse_pediu_retry(void) {
  int pedido = pediuRetryFlag;
  pediuRetryFlag = 0;
  return pedido;
}

// --- atualizar --------------------------------------------------------------------

// syncFocusedCardScroll (02) parte horizontal: o cartaz em foco inteiro dentro
// da pista, com a folga oficial de 26px dos dois lados.
static void fileiraAlvo(int f, float visivel, float *alvo, float *max) {
  float conteudo = (float)fs[f].n * NV_TMB_CARD_PASSO - NV_TMB_CARD_GAP;
  float desej = rolar[f], esq = (float)focoI * NV_TMB_CARD_PASSO, dir = esq + NV_TMB_CARD_W;
  *max = fmaxf(0.0f, conteudo - visivel);
  if (esq < desej + NV_TMB_SCROLL_PAD) desej = esq - NV_TMB_SCROLL_PAD;
  if (dir > desej + visivel - NV_TMB_SCROLL_PAD) desej = dir - visivel + NV_TMB_SCROLL_PAD;
  *alvo = anim_clamp(desej, 0.0f, *max);
}

// syncFocusedCardScroll (02) parte vertical: o hero fica visivel na primeira
// fileira; nas outras, o titulo da fileira entra pelo topo (36) e o cartaz
// nao passa do fundo (56).
static float shellAlvo(void) {
  if (focoF <= 0) return 0.0f;
  float railTop = TMB_RAILS_Y + (float)focoF * (TMB_RAIL_ALT + NV_TMB_RAILS_GAP);
  float cardTop = railTop + TMB_RAIL_TIT_H + NV_TMB_RAIL_TIT_MB + NV_TMB_TRACK_PADT;
  float cardBottom = cardTop + NV_TMB_CARD_H;
  float nextTop = scrollY;
  if (railTop < scrollY + NV_TMB_SCROLL_TOPO) nextTop = railTop - NV_TMB_SCROLL_TOPO;
  else if (cardBottom > scrollY + TMB_TELA_H - NV_TMB_SCROLL_BAIXO)
    nextTop = cardBottom - (TMB_TELA_H - NV_TMB_SCROLL_BAIXO);
  float maxTop = fmaxf(0.0f,
                       TMB_RAILS_Y + (float)nFs * (TMB_RAIL_ALT + NV_TMB_RAILS_GAP) -
                       NV_TMB_RAILS_GAP + NV_TMB_SHELL_PADB - TMB_TELA_H);
  return anim_clamp(nextTop, 0.0f, maxTop);
}

void tmdb_browse_atualizar(float dt, unsigned agora) {
  (void)agora;
  if (!aberto) return;
  int reduzida = ajustes_animacoes_reduzidas();
  tempo += reduzida ? 0.0f : dt;
  focoT = reduzida ? 1.0f : anim_mola(focoT, 1.0f, dt, 14.0f);
  // startPendingPosterHold: o timer de 650ms abre o menu com a tecla ainda
  // pressionada; o keyup depois dele nao faz mais nada.
  if (okPendente && SDL_GetTicks() - okInicio >= NV_TMB_HOLD_MS) {
    okPendente = 0;
    okDisparou = 1;
    abrirMenuFoco();
  }
  if (estado != TMB_PRONTO) return;
  float visivel = TMB_TELA_W - 2.0f * NV_TMB_X;
  for (int f = 0; f < nFs; f++) {
    if (fs[f].n <= 0) continue;
    float alvo, max;
    fileiraAlvo(f, visivel, &alvo, &max);
    rolar[f] = reduzida ? alvo : anim_mola(rolar[f], alvo, dt, 10.0f);
    rolar[f] = anim_clamp(rolar[f], 0.0f, max);
  }
  float alvoY = shellAlvo();
  scrollY = reduzida ? alvoY : anim_mola(scrollY, alvoY, dt, 10.0f);
}

// --- desenho ----------------------------------------------------------------------

static void paraMaiusculas(char *s) {
  for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
}

// renderLoading / renderError / estado vazio, centrados como
// .tmdb-entity-state / .tmdb-entity-empty.
static void desenharEstado(void) {
  float cy = TMB_TELA_H * 0.5f;
  if (estado == TMB_CARREGANDO) {
    float pulso = ajustes_animacoes_reduzidas() ? 1.0f : 0.55f + 0.45f * sinf(tempo * 3.0f);
    TxtLinha l = txt_linha(TXT_TMB_DESC, i18n("Loading..."), 179, 179, 179, 255);
    txt_desenhar_alpha(l, (TMB_TELA_W - l.w) * 0.5f, cy - l.h * 0.5f, pulso);
    return;
  }
  if (estado == TMB_ERRO) {
    // .tmdb-entity-state-title (components-55.css:282-288, max-width 900) over
    // the always-focused .tmdb-entity-retry (components-55.css:298-313, renderError
    // puts initial focus on it): min-height 64, margin-top 28, padding 0 32,
    // radius 999, focused = 1px white border + 3px ring rgba(255,255,255,.22)
    // over --focus-bg #303030. The flex column is centered as one block.
    TxtLinha t = txt_linha_corta(TXT_G40B, erro, 255, 255, 255, 255, 900.0f);
    const char *rot = ajustes_idioma_ingles() ? "Retry" : i18n("Tentar novamente");
    TxtLinha b = txt_linha(TXT_TMB_DESC, rot, 255, 255, 255, 255);
    GfxRect p = { (TMB_TELA_W - (b.w + 64.0f)) * 0.5f,
                  cy - ((float)t.h + 28.0f + 64.0f) * 0.5f + (float)t.h + 28.0f,
                  b.w + 64.0f, 64.0f };
    txt_desenhar(t, (TMB_TELA_W - t.w) * 0.5f, p.y - 28.0f - (float)t.h);
    gfx_anel_fora(p, 32.0f / p.h, 0.0f, 3.0f, 1.0f, 1.0f, 1.0f, 0.22f);
    gfx_cor(p, 32.0f / p.h, 0.188f, 0.188f, 0.188f, 1.0f);
    gfx_anel(p, 32.0f / p.h, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    txt_desenhar(b, p.x + (p.w - b.w) * 0.5f, p.y + (p.h - b.h) * 0.5f);
    return;
  }
  // VAZIO: titulo + subtitulo da oficial.
  TxtLinha t = txt_linha(TXT_G40B, i18n("No titles found"), 255, 255, 255, 255);
  txt_desenhar(t, (TMB_TELA_W - t.w) * 0.5f, cy - 40.0f);
  TxtLinha s = txt_linha_corta(TXT_TMB_DESC,
                               i18n("TMDB does not currently have browseable titles for this selection."),
                               179, 179, 179, 255, 760.0f);
  txt_desenhar(s, (TMB_TELA_W - s.w) * 0.5f, cy + 14.0f);
}

// renderHero (01). O copy e empilhado DE BAIXO (justify-end da oficial), com
// o logo 280x120 em fluxo acima do titulo quando existe. O backdrop e o
// fundo do primeiro item que o tiver (getHeroBackdrop), cover cheio do hero
// a 0.16 com o scrim 90deg rgba(bg, 1/.94/.72/.42) por cima
// (components-55.css:334-360).
static void desenharHero(float a) {
  char maiusculas[64], meta[160];
  float x = NV_TMB_X, y = NV_TMB_HERO_ALT - NV_TMB_HERO_PADY;
  // .tmdb-entity-hero-copy: max-width 1050 com padding safe-x dos dois lados.
  float larguraTexto = 1050.0f - 2.0f * NV_TMB_X;
  for (int f = 0; f < nFs; f++) {
    int achou = 0;
    for (int i = 0; i < fs[f].n; i++) {
      if (fs[f].itens[i].fundo[0]) {
        GLuint t = tex_obter_ajustada(fs[f].itens[i].fundo,
                                      (int)TMB_TELA_W, (int)NV_TMB_HERO_ALT);
        if (t)
          gfx_rect((GfxRect){ 0, 0, TMB_TELA_W, NV_TMB_HERO_ALT }, t,
                   GFX_SNAP, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.16f * a);
        achou = 1;
        break;
      }
    }
    if (achou) break;
  }
  { // scrim: linear-gradient(90deg, rgba(bg,1) 0%, .94 26%, .72 60%, .42 100%)
    static const float pos[] = { 0.0f, 0.26f, 0.60f, 1.0f };
    static const float alfa[] = { 1.0f, 0.94f, 0.72f, 0.42f };
    const float tom = 13.0f / 255.0f;
    for (int i = 0; i < 3; i++) {
      float base = alfa[i + 1] * a;
      float topo = (alfa[i] - alfa[i + 1]) * a / (1.0f - base);
      gfx_rect((GfxRect){ TMB_TELA_W * pos[i], 0,
                          TMB_TELA_W * (pos[i + 1] - pos[i]), NV_TMB_HERO_ALT },
               0, GFX_VEU_CSS, 1.0f, 2.0f, 1.0f, base, tom, tom, tom, topo);
    }
  }
  snprintf(maiusculas, sizeof maiusculas, "%s",
           rotuloEntidade(cab.tipo[0] ? cab.tipo : pars.tipoEntidade));
  paraMaiusculas(maiusculas);
  // meta: [originCountry, secondaryLabel].filter(Boolean).join(" • ")
  if (cab.pais[0] && cab.secundario[0])
    snprintf(meta, sizeof meta, "%s • %s", cab.pais, cab.secundario);
  else snprintf(meta, sizeof meta, "%s%s", cab.pais, cab.secundario);
  if (cab.descricao[0]) {
    float h = txt_bloco_corta(TXT_TMB_DESC, cab.descricao, 255, 255, 255, x, 0.0f,
                              900.0f, 34.8f, 0, 4);
    txt_bloco_corta(TXT_TMB_DESC, cab.descricao, 255, 255, 255, x, y - h, 900.0f, 34.8f, a, 4);
    y -= h + 14.0f;
  }
  // Stack steps use the CSS line-heights (meta 25/32.5, title 64/65.28,
  // eyebrow 20/25), centering the raster box inside the CSS line box.
  if (meta[0]) {
    TxtLinha m = txt_linha_corta(TXT_TMB_META, meta, 255, 255, 255, 255, larguraTexto);
    txt_desenhar_alpha(m, x, y - 32.5f + (32.5f - (float)m.h) * 0.5f, 0.78f * a);
    y -= 32.5f + 16.0f;
  }
  { TxtLinha t = txt_linha_corta(TXT_TMB_TITULO, cab.nome[0] ? cab.nome : i18n("Unknown"),
                                 255, 255, 255, 255, larguraTexto);
    txt_desenhar_alpha(t, x, y - 65.28f + (65.28f - (float)t.h) * 0.5f, a);
    y -= 65.28f; }
  if (cab.logo[0]) {
    y -= 16.0f;
    GLuint t = tex_obter_larg(cab.logo, NV_TMB_LOGO_W);
    if (t) {
      gfx_tex_aspect_atual = tex_aspecto(cab.logo);
      gfx_rect((GfxRect){ x, y - NV_TMB_LOGO_H, NV_TMB_LOGO_W, NV_TMB_LOGO_H },
               t, GFX_CARD, 0, 0, 0, 0, 1, 1, 1, a);
      gfx_tex_aspect_atual = 0.0f;
    }
    y -= NV_TMB_LOGO_H + 12.0f;
  } else y -= 12.0f;
  { TxtLinha eb = txt_linha(TXT_TMB_EYE, maiusculas, 179, 179, 179, 255);
    txt_desenhar_alpha(eb, x, y - 25.0f + (25.0f - (float)eb.h) * 0.5f, a); }
}

// Selo "assistido": disco com o check (renderTitleWatchedBadge, "Watched").
static void seloVisto(GfxRect poster, float a) {
  GfxRect d = { poster.x + poster.w - 46.0f, poster.y + 10.0f, 36.0f, 36.0f };
  gfx_cor(d, 0.5f, 0.16f, 0.17f, 0.19f, 0.92f * a);
  gfx_icone((GfxRect){ d.x + 6.0f, d.y + 6.0f, d.w - 12.0f, d.h - 12.0f }, "aj_check",
            0.30f, 0.85f, 0.39f, a);
}

// renderRail (01): titulo "Movie • Popular" e o track de cartazes.
static void desenharFileira(int f, float a) {
  float x0 = NV_TMB_X, y = TMB_RAILS_Y + (float)f * (TMB_RAIL_ALT + NV_TMB_RAILS_GAP) - scrollY;
  float trackY = y + TMB_RAIL_TIT_H + NV_TMB_RAIL_TIT_MB + NV_TMB_TRACK_PADT;
  // The browser snaps each card image to device pixels (646.8 -> 647);
  // a 1px offset shifts every poster pixel (see-all lane, vertudo.c).
  { const float pxu = gfx_px_por_unidade();
    if (pxu > 0.0f) trackY = roundf(trackY * pxu) / pxu; }
  float visivel = TMB_TELA_W - 2.0f * NV_TMB_X;
  if (y + TMB_RAIL_ALT < 0.0f || y > TMB_TELA_H) return;
  { char rot[120];
    snprintf(rot, sizeof rot, "%s • %s", rotuloFonte(fs[f].tipo),
             rotuloFileiraTipo(fs[f].fileiraTipo));
    TxtLinha t = txt_linha(TXT_TMB_RAIL, rot, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x0, y, a); }
  gfx_recorte(x0, fmaxf(0.0f, y), visivel,
              fminf(TMB_TELA_H - y, TMB_RAIL_ALT - TMB_RAIL_TIT_H - NV_TMB_RAIL_TIT_MB + 40.0f));
  float x = x0 - rolar[f];
  for (int i = 0; i < fs[f].n; i++, x += NV_TMB_CARD_PASSO) {
    const TmdbBrowseItem *it = &fs[f].itens[i];
    int focado = f == focoF && i == focoI;
    float fa = focado ? focoT : 0.0f;
    if (x + NV_TMB_CARD_W < x0 || x > TMB_TELA_W) continue;
    GfxRect embrulho = { x, trackY, NV_TMB_CARD_W, NV_TMB_CARD_H };
    // O poster-wrap tem borda de 2px (transparente ou --secondary-color
    // focado, com sombra externa de 2px na mesma cor): a imagem vive dentro
    // da borda (components-55/56.css). Focado, o wrap escala 1.02.
    GfxRect poster = { x + 2.0f, trackY + 2.0f,
                       NV_TMB_CARD_W - 4.0f, NV_TMB_CARD_H - 4.0f };
    if (focado) {
      const float s = 1.0f + 0.02f * fa;
      const float cx = embrulho.x + embrulho.w * 0.5f;
      const float cy = embrulho.y + embrulho.h * 0.5f;
      embrulho.x = cx - embrulho.w * 0.5f * s;
      embrulho.y = cy - embrulho.h * 0.5f * s;
      embrulho.w *= s; embrulho.h *= s;
      poster.x = cx - poster.w * 0.5f * s;
      poster.y = cy - poster.h * 0.5f * s;
      poster.w *= s; poster.h *= s;
      const float tom = 245.0f / 255.0f; // --secondary-color #f5f5f5
      gfx_anel_fora(embrulho, NV_TMB_CARD_RAIO / NV_TMB_CARD_H, 0.0f, 2.0f,
                    tom, tom, tom, a * (0.5f + 0.5f * fa));
      gfx_anel(embrulho, NV_TMB_CARD_RAIO / NV_TMB_CARD_H, 2.0f,
               tom, tom, tom, a * (0.5f + 0.5f * fa));
    }
    // Poster no tamanho exato do dispositivo (tex_obter_ajustada, o caminho
    // que bate com o frame do navegador nos passos 19/24).
    GLuint t = 0;
    float aspecto = 0.0f;
    if (it->poster[0]) {
      const float pxu = gfx_px_por_unidade();
      int dw = pxu > 0.0f ? (int)lrintf((NV_TMB_CARD_W - 4.0f) * pxu) : 0;
      int dh = pxu > 0.0f ? (int)lrintf((NV_TMB_CARD_H - 4.0f) * pxu) : 0;
      if (dw > 0 && dh > 0) {
        t = tex_obter_ajustada(it->poster, dw, dh);
        if (t) aspecto = dw / (float)dh;
      }
      if (!t) t = tex_obter_larg(it->poster, NV_TMB_CARD_W - 4.0f);
    }
    if (t) {
      // GFX_CARD legacy: unfocused art is dimmed x0.80 and focused art gets
      // a specular sweep. The official card has neither (border/shadow/
      // scale only): foco=1 cancels the dim, varre pushes the sweep off
      // the poster, borda off (same recipe as vertudo.c see-all/folder).
      float oldCover = gfx_card_forcar_cover_atual;
      float oldVeu = gfx_card_veu_tela_atual;
      float oldBorda = gfx_borda_foco_atual;
      float oldVarre = gfx_varre_atual;
      float oldAspect = gfx_tex_aspect_atual;
      float oldHeroi[4];
      memcpy(oldHeroi, gfx_card_heroi_veu_atual, sizeof oldHeroi);
      gfx_card_forcar_cover_atual = 1.0f;
      gfx_card_veu_tela_atual = 0.0f;
      gfx_borda_foco_atual = 0.0f;
      gfx_varre_atual = 10000.0f;
      memset(gfx_card_heroi_veu_atual, 0, sizeof gfx_card_heroi_veu_atual);
      gfx_tex_aspect_atual = aspecto > 0.0f ? aspecto : tex_aspecto(it->poster);
      gfx_rect(poster, t, GFX_CARD, 1.0f, 0, 0,
               (NV_TMB_CARD_RAIO - 2.0f) / (NV_TMB_CARD_H - 4.0f), 1, 1, 1, a);
      gfx_card_forcar_cover_atual = oldCover;
      gfx_card_veu_tela_atual = oldVeu;
      gfx_borda_foco_atual = oldBorda;
      gfx_varre_atual = oldVarre;
      gfx_tex_aspect_atual = oldAspect;
      memcpy(gfx_card_heroi_veu_atual, oldHeroi, sizeof oldHeroi);
    } else {
      gfx_cor(poster, (NV_TMB_CARD_RAIO - 2.0f) / (NV_TMB_CARD_H - 4.0f),
              34.0f / 255.0f, 34.0f / 255.0f, 34.0f / 255.0f, a); // --card-bg
    }
    if (it->visto) seloVisto(poster, a);
    float ty = embrulho.y + embrulho.h + 10.0f;
    { TxtLinha l = txt_linha_corta(TXT_CALLOUT, it->titulo[0] ? it->titulo : "Untitled",
                                   255, 255, 255, 255, NV_TMB_CARD_W);
      txt_desenhar_alpha(l, x, ty, a);
      ty += l.h + 4.0f; }
    if (it->ano[0]) {
      TxtLinha l = txt_linha(TXT_TMB_ANO, it->ano,
                             focado ? 255 : 179, focado ? 255 : 179,
                             focado ? 255 : 179, 255);
      txt_desenhar_alpha(l, x, ty, focado ? 0.82f * a : a);
    }
  }
  if (fs[f].carregando) {
    float pulso = ajustes_animacoes_reduzidas() ? 1.0f : 0.55f + 0.45f * sinf(tempo * 3.0f);
    TxtLinha l = txt_linha(TXT_CAPTION2, i18n("Loading..."), 170, 176, 196, 255);
    txt_desenhar_alpha(l, x + 10.0f, trackY + NV_TMB_CARD_H * 0.5f - l.h * 0.5f, pulso * a);
  }
  gfx_sem_recorte();
}

// NuvioDialog do menu: painel de 37.5vw centrado, titulo do titulo, "Title
// actions" e as opcoes de getPosterOptions na ordem.
static void desenharMenu(float a) {
  float w = TMB_TELA_W * 0.375f, x = (TMB_TELA_W - w) * 0.5f;
  float y = (TMB_TELA_H - 320.0f) * 0.5f;
  GfxRect painel = { x, y, w, 320.0f };
  gfx_cor(painel, 16.0f / painel.h, 0.10f, 0.11f, 0.13f, 0.98f * a);
  { TxtLinha t = txt_linha_corta(TXT_TITULO3, menuTitulo, 246, 246, 248, 255, w - 64.0f);
    txt_desenhar_alpha(t, x + 32.0f, y + 28.0f, a); }
  { TxtLinha s = txt_linha(TXT_CAPTION2, i18n("Title actions"), 170, 176, 196, 255);
    txt_desenhar_alpha(s, x + 32.0f, y + 28.0f + 48.0f, a); }
  float by = y + 110.0f;
  for (int i = 0; i < TMB_ACOES_N; i++) {
    int focado = i == menuFoco;
    GfxRect b = { x + 32.0f, by, w - 64.0f, 56.0f };
    if (focado) gfx_anel_fora(b, 12.0f / b.h, 2.0f, 2.0f, 0.55f, 0.55f, 0.60f, a);
    gfx_cor(b, 12.0f / b.h, focado ? 0.22f : 0.14f, focado ? 0.23f : 0.15f,
            focado ? 0.26f : 0.17f, a);
    { TxtLinha l = txt_linha(TXT_BODY, menuRotuloDe(i), focado ? 255 : 220,
                             focado ? 255 : 222, focado ? 255 : 230, 255);
      txt_desenhar_alpha(l, b.x + 20.0f, b.y + (b.h - l.h) * 0.5f, a); }
    by += b.h + 8.0f;
  }
}

void tmdb_browse_desenhar(unsigned agora) {
  (void)agora;
  if (!aberto) return;
  // --bg-color #0d0d0d (components-55.css:237 shell background).
  gfx_cor((GfxRect){ 0, 0, TMB_TELA_W, TMB_TELA_H }, 0,
          13.0f / 255.0f, 13.0f / 255.0f, 13.0f / 255.0f, 1.0f);
  float a = ajustes_animacoes_reduzidas() ? 1.0f : anim_clamp(tempo / 0.35f, 0.0f, 1.0f);
  if (estado == TMB_PRONTO && nFs > 0) {
    desenharHero(a);
    for (int f = 0; f < nFs; f++) desenharFileira(f, a);
  } else {
    desenharEstado();
  }
  if (menuAberto) desenharMenu(1.0f);
}

// --- acessores de teste ------------------------------------------------------------

int tmdb_browse_aberto(void) { return aberto; }
const char *tmdb_browse_chave_estado(void) { return chave; }
int tmdb_browse_estado(void) { return estado; }
const char *tmdb_browse_erro_texto(void) { return erro; }
const char *tmdb_browse_hero_titulo(void) { return cab.nome[0] ? cab.nome : "Unknown"; }
const char *tmdb_browse_hero_rotulo(void) {
  return rotuloEntidade(cab.tipo[0] ? cab.tipo : pars.tipoEntidade);
}
const char *tmdb_browse_hero_meta(void) {
  static char meta[160];
  if (cab.pais[0] && cab.secundario[0]) snprintf(meta, sizeof meta, "%s • %s", cab.pais, cab.secundario);
  else snprintf(meta, sizeof meta, "%s%s", cab.pais, cab.secundario);
  return meta;
}
int tmdb_browse_n_fileiras(void) { return nFs; }
const char *tmdb_browse_fileira_titulo(int f) {
  static char rot[120];
  if (f < 0 || f >= nFs) return "";
  snprintf(rot, sizeof rot, "%s • %s", rotuloFonte(fs[f].tipo),
           rotuloFileiraTipo(fs[f].fileiraTipo));
  return rot;
}
int tmdb_browse_fileira_n(int f) { return f >= 0 && f < nFs ? fs[f].n : 0; }
const char *tmdb_browse_item_titulo(int f, int i) {
  const TmdbBrowseItem *it = itemDe(f, i);
  return it && it->titulo[0] ? it->titulo : "Untitled";
}
int tmdb_browse_foco_fileira(void) { return focoF; }
int tmdb_browse_foco_coluna(void) { return focoI; }
int tmdb_browse_menu_aberto(void) { return menuAberto; }
int tmdb_browse_menu_n(void) { return menuAberto ? TMB_ACOES_N : 0; }
const char *tmdb_browse_menu_rotulo(int i) { return menuAberto ? menuRotuloDe(i) : ""; }
const char *tmdb_browse_menu_titulo(void) { return menuAberto ? menuTitulo : ""; }
int tmdb_browse_menu_foco(void) { return menuAberto ? menuFoco : -1; }

#else
typedef int tmb_browse_flag_off_vazio;   // TU nao vazio com a flag desligada
#endif
