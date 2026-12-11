// TELA "TMDB ENTITY BROWSE" (checkpoint 21) — o equivalente nativo da rota
// `tmdbEntityBrowse` oficial (js/ui/screens/tmdb/tmdbEntityBrowseScreen.js e
// os metodos 01/02/03). Ver tmdb_browse.c. Tudo opt-in do app da casa.
#ifndef NV_TMDB_BROWSE_H
#define NV_TMDB_BROWSE_H
#include <stddef.h>
#include <SDL2/SDL.h>

#ifdef NV_TPK_NUVIO_HOME

// --- geometria medida nas folhas oficiais (components-55/56.css) -------------
// O canvas logico e sempre 1920x1080, entao valem as regras de tela larga
// (@media min-width:1520px): hero 560, cartao 280x420, safe-x =
// clamp(32px, 3.6vw, 72px) = 69.12 a 1920 (base.css:33-34). O bloco Tizen
// curto (@media max-height:1140px, hero 35vh / cartao 20vh) e residuo de
// classe de renderer anotado no comentario do issue.
#define NV_TMB_X             69.0f   // --tmdb-entity-safe-x (clamp 3.6vw)
#define NV_TMB_HERO_ALT     560.0f   // min-height 560 (wide)
#define NV_TMB_HERO_PADY     66.0f   // padding-bottom do copy (topo: 74)
#define NV_TMB_LOGO_W       280.0f
#define NV_TMB_LOGO_H       120.0f
#define NV_TMB_CARD_W       280.0f   // flex-basis wide
#define NV_TMB_CARD_H       420.0f   // poster-wrap wide
#define NV_TMB_CARD_GAP      24.0f   // gap do track
#define NV_TMB_CARD_PASSO   (NV_TMB_CARD_W + NV_TMB_CARD_GAP)
#define NV_TMB_CARD_RAIO     12.0f
#define NV_TMB_RAILS_GAP     30.0f   // vao entre fileiras
#define NV_TMB_RAILS_TOPO    28.0f   // padding-top do bloco de fileiras
#define NV_TMB_RAIL_TIT_MB   14.0f   // margem sob o titulo da fileira
#define NV_TMB_TRACK_PADT     4.0f
#define NV_TMB_TRACK_PADB    16.0f
#define NV_TMB_SHELL_PADB    56.0f   // padding-bottom do shell rolavel
// Alvos de rolagem do syncFocusedCardScroll (metodos-02): folga do track
// horizontal e do shell vertical.
#define NV_TMB_SCROLL_PAD    26.0f
#define NV_TMB_SCROLL_TOPO   36.0f
#define NV_TMB_SCROLL_BAIXO  56.0f
// POSTER_HOLD_DELAY_MS: OK segurado no cartaz abre o menu de opcoes.
#define NV_TMB_HOLD_MS       650

// --- dados publicados pelo roteador ------------------------------------------
// A rede fica fora deste modulo: quem busca o fetchEntityBrowse e quem monta a
// tela (app.c) e publica o resultado pronto aqui, como o TmdbMetadataService
// publica `data` na web. Nada aqui faz rede nem disco.
#define NV_TMB_ITENS_MAX     32
#define NV_TMB_FILEIRAS_MAX   8

typedef struct {
  char id[48];
  char tipo[16];        // "movie" | "series" (data-item-type)
  char titulo[96];      // name || "Untitled"
  char ano[8];          // releaseYear: primeiro (19|20)xx do releaseInfo
  char poster[320];
  char fundo[320];      // background || backdrop
  int  visto;           // isTitleItemWatched
} TmdbBrowseItem;

typedef struct {
  char chave[48];       // key || `${mediaType||movie}:${railType||popular}`
  char tipo[16];        // mediaType: "movie" | "tv"
  char fileiraTipo[24]; // railType: "popular" | "top_rated" | "recent"
  TmdbBrowseItem itens[NV_TMB_ITENS_MAX];
  int  n;
  int  pagina;          // currentPage (1 = primeira)
  int  temMais;         // hasMore
  int  carregando;      // isLoading
} TmdbBrowseFileira;

typedef struct {
  char tipo[16];        // kind: "company" | "network"
  char nome[96];        // header.name
  char pais[64];        // originCountry
  char secundario[64];  // secondaryLabel
  char descricao[384];  // header.description
  char logo[320];       // header.logo
} TmdbBrowseCabeca;

typedef struct {
  char tipoEntidade[16];  // entityKind: "company" | "network"
  char idEntidade[24];    // entityId: so digitos > 0
  char fonte[16];         // sourceType: "movie" | "tv"
  char nome[96];          // entityName (fallback do erro)
} TmdbBrowseParams;

// Estados da tela: carregando -> (pronto | vazio | erro), como renderLoading /
// render / renderError.
enum {
  TMB_CARREGANDO = 0,
  TMB_PRONTO,
  TMB_VAZIO,
  TMB_ERRO
};

// --- ciclo (mesmo contrato das outras telas) ---------------------------------
void tmdb_browse_abrir(const TmdbBrowseParams *p);
void tmdb_browse_fechar(void);
void tmdb_browse_evento(const SDL_Event *e);
void tmdb_browse_atualizar(float dt, unsigned agora);
void tmdb_browse_desenhar(unsigned agora);

// Pedidos que a tela NAO resolve sozinha — o roteador em app.c os consome.
int  tmdb_browse_quer_sair(void);   // Voltar: quem restitui a pagina do titulo e o roteador
int  tmdb_browse_pediu_detalhe(char *id, size_t nid, char *tipo, size_t nt);
int  tmdb_browse_pediu_pagina(char *chave, size_t n, int *pagina); // loadMoreRail
int  tmdb_browse_pediu_biblioteca(char *id, size_t n, TmdbBrowseItem *item,
                                  int *salvo);                     // menu: toggleLibrary
int  tmdb_browse_pediu_assistido(char *id, size_t n, char *tipo, size_t nt,
                                 int *visto);                       // menu: toggleWatched
int  tmdb_browse_pediu_retry(void);                                 // error state: retry load

// O roteador publica o retrato do TMDB; oVoltar da pagina do titulo chama
// restaurar para a tela retomar o cartaz que estava em foco.
void tmdb_browse_receber_dados(const TmdbBrowseCabeca *cab, const TmdbBrowseFileira *fs, int n);
void tmdb_browse_erro_carregar(const char *mensagem);
void tmdb_browse_restaurar(void);
// Pagina seguinte de UMA fileira (loadMoreRail): merge pela chave, foco intacto.
void tmdb_browse_receber_pagina(const char *chave, const TmdbBrowseFileira *f);

// --- so para os testes de host (tests/tmdb_browse_nuvio.c) --------------------
int         tmdb_browse_aberto(void);
const char *tmdb_browse_chave_estado(void);   // getRouteStateKey; "" quando o id e invalido
int         tmdb_browse_estado(void);         // enum TMB_*
const char *tmdb_browse_erro_texto(void);
const char *tmdb_browse_hero_rotulo(void);    // entityKindLabel
const char *tmdb_browse_hero_titulo(void);    // header.name || "Unknown"
const char *tmdb_browse_hero_meta(void);      // pais • secundario
int         tmdb_browse_n_fileiras(void);
const char *tmdb_browse_fileira_titulo(int f); // mediaLabel • railLabel
int         tmdb_browse_fileira_n(int f);
const char *tmdb_browse_item_titulo(int f, int i);
int         tmdb_browse_foco_fileira(void);
int         tmdb_browse_foco_coluna(void);    // indice dentro da fileira em foco
int         tmdb_browse_menu_aberto(void);
int         tmdb_browse_menu_n(void);
const char *tmdb_browse_menu_rotulo(int i);
const char *tmdb_browse_menu_titulo(void);
int         tmdb_browse_menu_foco(void);

#endif /* NV_TPK_NUVIO_HOME */
#endif
