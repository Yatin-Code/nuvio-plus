// Nuvio Plus 1.8.2 offline parity tests for Home dialog guards, hold menus,
// and focus restoration: T241, T253, T276, T277, T278, T291, T292, T293.
//
// Compiles src/home.c directly with lightweight deterministic stubs and an
// isolated NUVIO_DADOS directory. Never opens a window, GL context, or network.
#define NV_TESTE_HOME 1
#define NV_PERFIL_SESSAO_FORTE 1
#include <stdint.h>
static uint64_t gSessao = 1;
uint64_t perfis_sessao_geracao(void) { return gSessao; }
int perfis_sessao_atual(uint64_t g) { return g == gSessao; }
#include "../src/home.c"
#include "../src/dados.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Uint32 gTicks = 1000;
Uint32 SDL_GetTicks(void) { return gTicks; }

static int gDetailAberto, gPlayerAberto, gCtxAberto, gStreamAberto;
static int gDetailIdx, gPlayerIdx;
static int gPlayerDoInicioCalls, gStreamAbrirCalls, gCtxAbrirCalls;
static int gCtxAbrirCartazHomeCalls, gCtxUltimoIdx = -1;
static int gVistoEpCalls, gVistoTituloCalls, gDescRemontarCalls, gDescTirarCwCalls;

int detail_aberto(void) { return gDetailAberto; }
int detail_indice(void) { return gDetailIdx; }
int player_aberto(void) { return gPlayerAberto; }
int player_indice(void) { return gPlayerIdx; }
void player_do_inicio(void) { gPlayerDoInicioCalls++; }
int ctx_aberto(void) { return gCtxAberto; }
void ctx_abrir(int idx) { gCtxAbrirCalls++; gCtxUltimoIdx = idx; }
#ifdef NV_TPK_NUVIO_HOME
void ctx_abrir_cartaz_home(int idx) { gCtxAbrirCartazHomeCalls++; gCtxUltimoIdx = idx; }
#endif
void ctx_abrir_fileira(const char *chave, const char *titulo) { (void)chave; (void)titulo; }
void ctx_fileira(const char *chave, const char *titulo) { (void)chave; (void)titulo; }
void ctx_dispensar_retomar(int on) { (void)on; }
int stream_folha_aberta(void) { return gStreamAberto; }
int stream_lista_do_alvo(const char *alvo) { (void)alvo; return 1; }
int stream_n(void) { return 2; }
void stream_folha_contexto(const char *s) { (void)s; }
void stream_folha_nome(const char *s) { (void)s; }
void stream_folha_canal(int c) { (void)c; }
void stream_folha_item(int i) { (void)i; }
void stream_preferir(int i) { (void)i; }
void stream_folha_abrir(void) { gStreamAbrirCalls++; }
int fontepref_escolher_manual(const char *base) { (void)base; return 0; }

void vistoep_definir(const char *imdb, int t, int e, int v) { (void)imdb; (void)t; (void)e; (void)v; }
int visto_destinos(void) { return 0; }
int visto_episodios(const char *imdb, const char *tipo, const VistoPar *p, int n, int v, int d) {
  (void)imdb; (void)tipo; (void)p; (void)n; (void)v; (void)d;
  gVistoEpCalls++;
  return 1;
}
int visto_titulo(const char *imdb, const char *tipo, const int *temps, int nt, int v, int d) {
  (void)imdb; (void)tipo; (void)temps; (void)nt; (void)v; (void)d;
  gVistoTituloCalls++;
  return 1;
}
int desc_tirar_continuar(const char *imdb, int t, int e) {
  (void)imdb; (void)t; (void)e;
  gDescTirarCwCalls++;
  return 1;
}
void desc_remontar_fileiras(void) { gDescRemontarCalls++; }
void desc_sinopse_hero(const int *idx, int n) { (void)idx; (void)n; }
void desc_ocultar_vistos_atualizar(void) {}
int trakt_e_a_seguir(const char *imdb) { (void)imdb; return 0; }
int simkl_e_a_seguir(const char *imdb) { (void)imdb; return 0; }
int homevazio_ativo(int n) { (void)n; return 0; }
int homevazio_evento(const SDL_Event *e) { (void)e; return 0; }
int ponteiro_ok_longo(void) { return 0; }
void vertudo_colecao(const ColFolder *f) { (void)f; }
void vertudo_abrir(const char *b, const char *t, const char *id, const char *tit) {
  (void)b; (void)t; (void)id; (void)tit;
}
void colfileiras_sincronizar(void) {}
int trailer_aberto(void) { return 0; }
int trailer_dono(void) { return 0; }
void trailer_fechar(void) {}
int trailer_mostra_video(void) { return 0; }
void cachearte_marcar_grupo(int g, const char *u, int v, int e, int u2) { (void)g;(void)u;(void)v;(void)e;(void)u2; }
void cachearte_limpar_referencias_grupo(int g) { (void)g; }
void cachearte_estatisticas_pedir(void) {}
void tex_cache_marcar_larg(int g, const char *u, float l, int e, int u2) { (void)g;(void)u;(void)l;(void)e;(void)u2; }
int tex_falhou(const char *u) { (void)u; return 0; }
int tex_largura_fonte(const char *u) { (void)u; return 0; }
float tex_aspecto(const char *u) { (void)u; return 0.0f; }
unsigned long tex_hash_public(const char *u) { (void)u; return 0; }
unsigned tex_obter_hero_quente(const char *u) { (void)u; return 0; }
int tex_cor_classica(const char *u, float out[3]) { (void)u; (void)out; return 0; }
int memlog_android_fraco(void) { return 0; }
void heroPedirLogo_dummy(void) {}
int artehero_logo_sessao_pedir(const CatItem *c, int l, int ch) { (void)c;(void)l;(void)ch; return 0; }
int logo_selecionar(const CatItem *c, const char *u, char *dst, size_t n) { (void)c;(void)u; if (n) dst[0]=0; return 0; }
int gfx_escala_txt_v(void) { return 1; }
const char *i18n(const char *s) { return s; }
void glGenTextures(GLsizei n, GLuint *t) { (void)n; if (t) *t = 0; }
void glBindTexture(GLenum tr, GLuint t) { (void)tr; (void)t; }
void glTexParameteri(GLenum tr, GLenum p, GLint v) { (void)tr;(void)p;(void)v; }
void glDeleteTextures(GLsizei n, const GLuint *t) { (void)n; (void)t; }
void gfx_tex_esquecer(GLuint t) { (void)t; }
int perfis_ativo(void) { return 1; }
const char *addons_base_por_id(const char *id) { (void)id; return ""; }
const char *addons_nome_por_id(const char *id) { (void)id; return ""; }
void sync_proteger_ajustes_locais(void) {}
void ajustes_expandir_reset(void);

static int gExpandirPoster = 1;
static int gPosteresDeitados = 0;
static int gHomeLayout = HOME_LAYOUT_PADRAO;
int ajustes_expandir_poster(void) { return gExpandirPoster; }
float ajustes_expandir_poster_atraso(void) { return 0.2f; }
int ajustes_posteres_deitados(void) { return gPosteresDeitados; }
int ajustes_home_layout(void) { return gHomeLayout; }
int ajustes_home_layout_grid_oficial(void) { return 0; }
int ajustes_cw_ligado(void) { return 1; }
int ajustes_navegacao_horizontal_rapida(void) { return 0; }
int ajustes_cw_estilo(void) { return 0; }
int ajustes_cw_ordem(void) { return 0; }
int ajustes_cw_ok_toca(void) { return 0; }
int ajustes_rotulos_poster(void) { return 0; }
int ajustes_rotulos_poster_moderno(void) { return 0; }
int ajustes_rotulos_poster_layout(int moderna) { return moderna ? 0 : 0; }
int ajustes_hero_ligado(void) { return 0; }
int ajustes_ocultar_filmes_vistos(void) { return 0; }
int ajustes_bib_home(void) { return 0; }
int ajustes_animacoes_reduzidas(void) { return 1; }
int ajustes_fonte_manual(void) { return 0; }
int ajustes_itens_fileira(void) { return 24; }
int ajustes_idioma(void) { return 0; }
int ajustes_palco_fundo(void) { return 0; }
int ajustes_menu_topo(void) { return 0; }
int ajustes_cw_concluido(void) { return 90; }
float ajustes_espaco_fileiras(void) { return 1.0f; }
float ajustes_escala_cartaz(void) { return 1.0f; }
int ajustes_hero_tempo(void) { return 10; }
int ajustes_hero_fonte(void) { return 0; }
int ajustes_hero_transicao(void) { return 0; }
int ajustes_trailer_hero(void) { return 0; }
Uint32 ajustes_trailer_hero_espera_ms(void) { return 3000; }
int ajustes_palco_tempo(void) { return 0; }
int ajustes_vidro(void) { return 0; }
int ajustes_cw_thumb_episodio(void) { return 0; }
int ajustes_hero_notas(void) { return 0; }
void ajustes_acento(float *r, float *g, float *b) { *r=*g=*b=1.0f; }
int ajustes_tinta_foco(void) { return 255; }
int ajustes_tinta_foco2(void) { return 200; }
void ajustes_logo_preferencia(int *a, int *b) { if(a)*a=0; if(b)*b=0; }
int logo_preferir_ingles(void) { return 0; }

// Minimal stub for tex_prebusca_passo (anim_* and pressdip_* are inline in headers)
void tex_prebusca_passo(void) {}
int ajustes_amigos_estilo(void) { return 0; }
int ajustes_borda_foco(void) { return 0; }
float ajustes_conteudo_x(void) { return 0.0f; }
float ajustes_espaco_titulos(void) { return 0.0f; }
int ajustes_hero_arte_diferente(void) { return 0; }
int ajustes_largura_poster_dp(void) { return 0; }
int ajustes_relogio_ligado(void) { return 0; }
int ajustes_social(void) { return 0; }
float gfx_escala_tela_txt(void) { return 1.0f; }
float gfx_poster_k(void) { return 1.0f; }
void marco(const char *s) { (void)s; }
const char *tex_arquivo(const char *u) { (void)u; return NULL; }
GLuint tex_obter_logo_larg_qualquer(const char *u, float w) { (void)u; (void)w; return 0; }
#ifdef NV_TPK_NUVIO_HOME
int ajustes_home_layout_classico_oficial(void) { return 0; }
int ajustes_rail_moderna(void) { return 0; }
int ajustes_rail_recolhida(void) { return 0; }
int ajustes_nome_addon(void) { return 0; }
int ajustes_gradiente_foco_classico(void) { return 0; }
#endif
GLuint tex_obter_logo_larg(const char *u, float w) { (void)u; (void)w; return 0; }

static void resetGlobals(void) {
  gTicks = 1000;
  gDetailAberto = gPlayerAberto = gCtxAberto = gStreamAberto = 0;
  gDetailIdx = gPlayerIdx = 0;
  gPlayerDoInicioCalls = gStreamAbrirCalls = gCtxAbrirCalls = 0;
  gCtxAbrirCartazHomeCalls = 0;
  gCtxUltimoIdx = -1;
  gVistoEpCalls = gVistoTituloCalls = gDescRemontarCalls = gDescTirarCwCalls = 0;
  gSessao = 1;
  gExpandirPoster = 1;
  gPosteresDeitados = 0;
  gHomeLayout = HOME_LAYOUT_PADRAO;
  homeOculta = 0;
  homePainel = 0;
  home_abrir_sessao();
  focoHero = 0;
}

static CatItem gItems[30];
static void seedHome(void) {
  memset(gItems, 0, sizeof gItems);
  for (int i = 0; i < 20; i++) {
    snprintf(gItems[i].imdb, sizeof gItems[i].imdb, "tt%04d", 100 + i);
    snprintf(gItems[i].tipo, sizeof gItems[i].tipo, "series");
    snprintf(gItems[i].titulo, sizeof gItems[i].titulo, "Show %d", i);
    gItems[i].temporada = 1;
    gItems[i].episodio = i + 1;
    gItems[i].progresso = 40;
  }
  for (int i = 20; i < 30; i++) {
    snprintf(gItems[i].imdb, sizeof gItems[i].imdb, "tt%04d", 100 + i);
    snprintf(gItems[i].tipo, sizeof gItems[i].tipo, "movie");
    snprintf(gItems[i].titulo, sizeof gItems[i].titulo, "Movie %d", i);
  }
  CatFileira rows[3];
  memset(rows, 0, sizeof rows);
  snprintf(rows[0].chave, sizeof rows[0].chave, "continue_watching");
  snprintf(rows[0].titulo, sizeof rows[0].titulo, "Continue Watching");
  rows[0].ini = 0; rows[0].n = 20;
  snprintf(rows[1].chave, sizeof rows[1].chave, "row:\"special\"\\[1]");
  snprintf(rows[1].titulo, sizeof rows[1].titulo, "Special Row");
  rows[1].ini = 20; rows[1].n = 5;
  snprintf(rows[2].chave, sizeof rows[2].chave, "addon_movie_catalog");
  snprintf(rows[2].titulo, sizeof rows[2].titulo, "Movies");
  rows[2].ini = 25; rows[2].n = 5;
  cat_definir_tudo(gItems, 30, rows, 3);
  filsAplicadas = -1;
  sincronizarFileiras();
}

static int findRow(const char *chave) {
  for (int r = 0; r < nFileiras; r++)
    if (!strcmp(fileiras[r].chave, chave)) return r;
  return -1;
}

static void keyEvent(Uint32 type, SDL_Keycode sym, int repeat) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = type;
  e.key.keysym.sym = sym;
  e.key.repeat = (Uint8)repeat;
  home_evento_(&e);
}

static int failures = 0;
#define CHECK(cond, name) do { \
  if (!(cond)) { printf("FAIL %s (%s:%d)\n", name, __FILE__, __LINE__); failures++; } \
  else { printf("PASS %s\n", name); } \
} while (0)

// T276: Hold menu must NOT fire when screen becomes hidden/overlaid or focus moves.
static void testT276HoldGuards(void) {
  resetGlobals();
  seedHome();
  int r = findRow("addon_movie_catalog");
  assert(r >= 0);
  focoHero = 0; foco.fileira = r; foco.coluna = 0;

  // 1) Hidden screen mid-hold must cancel hold menu.
  keyEvent(SDL_KEYDOWN, SDLK_RETURN, 0);
  home_oculta(1);
  gTicks += NV_HOLD_MS + 50;
  home_atualizar_(0.016f, gTicks);
  CHECK(gCtxAbrirCalls == 0 && gCtxAbrirCartazHomeCalls == 0 && !okPressionando,
        "T276 hold cancelled when home_oculta(1)");

  // 2) Focus change mid-hold must NOT open menu on the new item.
  resetGlobals();
  seedHome();
  r = findRow("addon_movie_catalog");
  focoHero = 0; foco.fileira = r; foco.coluna = 0;
  keyEvent(SDL_KEYDOWN, SDLK_RETURN, 0);
  foco.coluna = 2;
  gTicks += NV_HOLD_MS + 50;
  home_atualizar_(0.016f, gTicks);
  CHECK(gCtxAbrirCalls == 0 && gCtxAbrirCartazHomeCalls == 0 && !okPressionando,
        "T276 hold cancelled when focus moves mid-hold");

  // 3) Overlay (detail_aberto) mid-hold must cancel hold menu.
  resetGlobals();
  seedHome();
  r = findRow("addon_movie_catalog");
  focoHero = 0; foco.fileira = r; foco.coluna = 0;
  keyEvent(SDL_KEYDOWN, SDLK_RETURN, 0);
  gDetailAberto = 1;
  gTicks += NV_HOLD_MS + 50;
  home_atualizar_(0.016f, gTicks);
  CHECK(gCtxAbrirCalls == 0 && gCtxAbrirCartazHomeCalls == 0 && !okPressionando,
        "T276 hold cancelled when detail opens mid-hold");

  // 4) Panel opened mid-hold cancels hold and suppresses KEYUP action.
  resetGlobals();
  seedHome();
  r = findRow("addon_movie_catalog");
  focoHero = 0; foco.fileira = r; foco.coluna = 0;
  keyEvent(SDL_KEYDOWN, SDLK_RETURN, 0);
  home_painel_aberto(1);
  keyEvent(SDL_KEYUP, SDLK_RETURN, 0);
  CHECK(pedidoAbrir == 0 && pedidoTocar == 0 && gCtxAbrirCalls == 0 &&
        gCtxAbrirCartazHomeCalls == 0 && !okPressionando,
        "T276 KEYUP after home_painel_aberto(1) suppressed");

  // 5) Normal hold opens menu once and subsequent KEYUP is consumed.
  resetGlobals();
  seedHome();
  r = findRow("addon_movie_catalog");
  focoHero = 0; foco.fileira = r; foco.coluna = 1;
  keyEvent(SDL_KEYDOWN, SDLK_RETURN, 0);
  gTicks += NV_HOLD_MS + 10;
  home_atualizar_(0.016f, gTicks);
  keyEvent(SDL_KEYUP, SDLK_RETURN, 0);
  CHECK((gCtxAbrirCalls + gCtxAbrirCartazHomeCalls) == 1 && pedidoAbrir == 0,
        "T276 normal hold opens menu once and consumes KEYUP");

  // 6) Non-key event (e.g. mouse motion) must not crash or read garbage key sym under UBSan.
  SDL_Event me;
  memset(&me, 0, sizeof me);
  me.type = SDL_MOUSEMOTION;
  home_evento_(&me);
  CHECK(1, "T276 non-key event handled safely");
}

// T291: Focus restoration keeps CW index (even >10) and every saved row scrollX,
// and horizontal move without catalog change updates saved itemId instead of snapping back.
static void testT291FocusRestore(void) {
  resetGlobals();
  seedHome();
  int cw = findRow("continue_watching");
  int mov = findRow("addon_movie_catalog");
  assert(cw >= 0 && mov >= 0);

  focoHero = 0;
  foco.fileira = cw;
  foco.coluna = 14;
  foco.colunaLembrada[cw] = 14;
  scrollX[cw] = 1500.0f;
  scrollX[mov] = 300.0f;
  posCapturar();

  // User moves right from 14 -> 15 with NO catalog revision change.
  foco.coluna = 15;
  foco.colunaLembrada[cw] = 15;
  posCapturar();

  // Now catalog refreshes and swaps item 14 and item 15.
  // If posCapturar kept stale itemId for col 14, focus will snap to 14 instead of following 15!
  CatItem tmp = gItems[14]; gItems[14] = gItems[15]; gItems[15] = tmp;
  CatFileira rows[3];
  memset(rows, 0, sizeof rows);
  snprintf(rows[0].chave, sizeof rows[0].chave, "continue_watching");
  snprintf(rows[0].titulo, sizeof rows[0].titulo, "Continue Watching");
  rows[0].ini = 0; rows[0].n = 20;
  snprintf(rows[1].chave, sizeof rows[1].chave, "row:\"special\"\\[1]");
  snprintf(rows[1].titulo, sizeof rows[1].titulo, "Special Row");
  rows[1].ini = 20; rows[1].n = 5;
  snprintf(rows[2].chave, sizeof rows[2].chave, "addon_movie_catalog");
  snprintf(rows[2].titulo, sizeof rows[2].titulo, "Movies");
  rows[2].ini = 25; rows[2].n = 5;
  cat_definir_tudo(gItems, 30, rows, 3);
  sincronizarFileiras();

  cw = findRow("continue_watching");
  mov = findRow("addon_movie_catalog");
  CHECK(foco.fileira == cw && foco.coluna == 14,
        "T291 posCapturar tracks moved CW item across refresh (no stale snap-back)");
  CHECK((int)scrollX[cw] == 1500 && (int)scrollX[mov] == 300,
        "T291 return restore preserves scrollX for CW and catalog rows");
}

// T278: Special rowKey characters matched via exact strcmp lookup.
static void testT278SpecialRowKey(void) {
  resetGlobals();
  seedHome();
  const char *tricky = "row:\"special\"\\[1]";
  int r = findRow(tricky);
  assert(r >= 0);
  focoHero = 0; foco.fileira = r; foco.coluna = 2;
  scrollX[r] = 340.0f;
  posCapturar();

  CatFileira rows[3];
  memset(rows, 0, sizeof rows);
  snprintf(rows[0].chave, sizeof rows[0].chave, "addon_movie_catalog");
  snprintf(rows[0].titulo, sizeof rows[0].titulo, "Movies");
  rows[0].ini = 25; rows[0].n = 5;
  snprintf(rows[1].chave, sizeof rows[1].chave, "continue_watching");
  snprintf(rows[1].titulo, sizeof rows[1].titulo, "Continue Watching");
  rows[1].ini = 0; rows[1].n = 20;
  snprintf(rows[2].chave, sizeof rows[2].chave, "%s", tricky);
  snprintf(rows[2].titulo, sizeof rows[2].titulo, "Special Row");
  rows[2].ini = 20; rows[2].n = 5;
  cat_definir_tudo(gItems, 30, rows, 3);
  sincronizarFileiras();

  r = findRow(tricky);
  CHECK(r == 2 && foco.fileira == 2 && foco.coluna == 2 && (int)scrollX[r] == 340,
        "T278 special rowKey chars preserved across reorder");
}

// T292: Poster expansion collapses immediately when expand turned off OR switched to landscape.
static void testT292PosterExpansion(void) {
  resetGlobals();
  seedHome();
  int mov = findRow("addon_movie_catalog");
  assert(mov >= 0);
  focoHero = 0; foco.fileira = mov; foco.coluna = 0;
  gExpandirPoster = 1;
  gPosteresDeitados = 0;
  gHomeLayout = HOME_LAYOUT_PADRAO;

  home_atualizar_(0.016f, gTicks);
  gTicks += 500;
  home_atualizar_(0.016f, gTicks);
  CHECK(expAbre > 0.9f, "T292 portrait poster expands when enabled");

  // Switch to landscape cards without moving focus: must collapse immediately!
  gPosteresDeitados = 1;
  sincronizarFileiras();
  // Re-simulate returning from settings before row rebuild or with same row index:
  expFileira = mov; expColuna = 0; expAbre = 1.0f;
  home_atualizar_(0.016f, gTicks + 16);
  CHECK(expAbre == 0.0f && expFileira == -1,
        "T292 poster collapses immediately after switching to landscape");

  // Turn expansion off: must collapse immediately.
  gPosteresDeitados = 0;
  expFileira = mov; expColuna = 0; expAbre = 1.0f;
  gExpandirPoster = 0;
  home_atualizar_(0.016f, gTicks + 32);
  CHECK(expAbre == 0.0f && expFileira == -1,
        "T292 poster collapses immediately when expansion disabled");

  // Turn expansion back on: restarts delay and expands again.
  gExpandirPoster = 1;
  home_atualizar_(0.016f, gTicks + 48);
  CHECK(expAbre == 0.0f && expFileira == mov,
        "T292 re-enabled expansion restarts delay from collapsed state");
  home_atualizar_(0.016f, gTicks + 500);
  CHECK(expAbre > 0.9f, "T292 re-enabled expansion expands after delay");
}

// T293: home_abrir_sessao must reset heroOcultoAntes (not shadowed local static).
static void testT293SessionReset(void) {
  resetGlobals();
  seedHome();
  home_oculta(1);
  home_atualizar_(0.016f, gTicks);
  // Start a new session with home visible.
  home_oculta(0);
  heroTrocaEm = 55555u;
  home_abrir_sessao();
  Uint32 savedTroca = heroTrocaEm;
  // First update after opening new session should NOT think home was previously hidden.
  gTicks += 200;
  home_atualizar_(0.016f, gTicks);
  CHECK(heroTrocaEm == savedTroca,
        "T293 home_abrir_sessao resets heroOcultoAntes without spurious return rearm");
  // Returning from detail_aberto still rearms heroTrocaEm once.
  gDetailAberto = 1;
  home_atualizar_(0.016f, gTicks + 100);
  gDetailAberto = 0;
  Uint32 beforeRet = gTicks + 116;
  home_atualizar_(0.016f, beforeRet);
  CHECK(heroTrocaEm == beforeRet + NV_HERO_INTERVALO_MS,
        "T293 returning from detail rearms hero interval");
}

#ifdef NV_TPK_NUVIO_HOME
// T253, T241, T277: CW hold menu guards, session invalidation, row-key restore, and >16 removals.
static void testT253T277CwMenu(void) {
  resetGlobals();
  seedHome();
  int cw = findRow("continue_watching");
  assert(cw >= 0);
  focoHero = 0; foco.fileira = cw; foco.coluna = 1;

  // Open CW menu, then hide Home -> menu must close and not restore stale focus.
  CHECK(cwMenuAbrir() == 1 && cwMenuAberto == 1, "T253 cwMenuAbrir succeeds on CW row");
  home_oculta(1);
  cwPassoPendentes(gTicks + 10);
  CHECK(cwMenuAberto == 0, "T253 cwMenu closes when home_oculta(1)");

  // Profile session change invalidates open CW menu and pending actions.
  home_oculta(0);
  foco.fileira = cw; foco.coluna = 1;
  CHECK(cwMenuAbrir() == 1, "T253 cwMenu reopens after unhiding");
  gSessao = 2;
  cwPassoPendentes(gTicks + 20);
  CHECK(cwMenuAberto == 0, "T253 cwMenu closes when profile session changes");

  // Pending start-over cancelled when home hidden or session changes.
  resetGlobals();
  seedHome();
  cw = findRow("continue_watching");
  foco.fileira = cw; foco.coluna = 0;
  assert(cwMenuAbrir() == 1);
  // Select CW_OP_INICIO
  for (int i = 0; i < cwMenuN; i++) if (cwMenuOps[i].acao == CW_OP_INICIO) cwMenuFoco = i;
  cwMenuAtivar();
  CHECK(cwPendInicio == 1, "T253 cwPendInicio armed on start-over");
  home_oculta(1);
  cwPassoPendentes(gTicks + 30);
  CHECK(cwPendInicio == 0, "T253 cwPendInicio cancelled when home hidden");

  // T241: activating Details clears any stale cwPendInicio/cwPendManual.
  resetGlobals();
  seedHome();
  cw = findRow("continue_watching");
  foco.fileira = cw; foco.coluna = 0;
  cwPendInicio = 1; cwPendManual = 1;
  assert(cwMenuAbrir() == 1);
  cwMenuFoco = 0; // CW_OP_DETALHES
  assert(cwMenuOps[0].acao == CW_OP_DETALHES);
  cwMenuAtivar();
  CHECK(cwPendInicio == 0 && cwPendManual == 0 && pedidoAbrir == 1,
        "T241 Details clears stale pending play/manual actions");

  // T253: cwMenuAbrir rejects while hidden/panel/detail/player/ctx are active.
  resetGlobals();
  seedHome();
  cw = findRow("continue_watching");
  foco.fileira = cw; foco.coluna = 0;
  gDetailAberto = 1;
  home_atualizar_(0.016f, gTicks);
  CHECK(cwMenuAbrir() == 0, "T253 cwMenuAbrir rejected while detail open");
  gDetailAberto = 0; gCtxAberto = 1;
  home_atualizar_(0.016f, gTicks + 16);
  CHECK(cwMenuAbrir() == 0, "T253 cwMenuAbrir rejected while ctx menu open");
  gCtxAberto = 0; home_painel_aberto(1);
  home_atualizar_(0.016f, gTicks + 32);
  CHECK(cwMenuAbrir() == 0, "T253 cwMenuAbrir rejected while panel open");

  // T253: cwMenuAtivar drops action if profile session changed.
  resetGlobals();
  seedHome();
  cw = findRow("continue_watching");
  foco.fileira = cw; foco.coluna = 0;
  CHECK(cwMenuAbrir() == 1, "T253 cwMenuAbrir succeeds before session change");
  gSessao = 99;
  cwMenuAtivar();
  CHECK(cwMenuAberto == 0 && pedidoAbrir == 0 && pedidoTocar == 0,
        "T253 cwMenuAtivar drops stale action after session change");

  // T277: open CW menu pauses poster expansion delay.
  resetGlobals();
  seedHome();
  int mov = findRow("addon_movie_catalog");
  foco.fileira = mov; foco.coluna = 0;
  home_atualizar_(0.016f, gTicks);
  cwMenuAberto = 1;
  home_atualizar_(0.016f, gTicks + 500);
  CHECK(expAbre == 0.0f, "T277 open cwMenu pauses poster expansion");
  cwMenuAberto = 0;

  // T277: cwMenuFechar restores row by key even when row index shifts while menu is open.
  resetGlobals();
  seedHome();
  cw = findRow("continue_watching");
  foco.fileira = cw; foco.coluna = 2;
  assert(cwMenuAbrir() == 1);
  // Reorder rows so continue_watching moves from index 0 to index 2.
  CatFileira rows[3];
  memset(rows, 0, sizeof rows);
  snprintf(rows[0].chave, sizeof rows[0].chave, "addon_movie_catalog");
  snprintf(rows[0].titulo, sizeof rows[0].titulo, "Movies");
  rows[0].ini = 25; rows[0].n = 5;
  snprintf(rows[1].chave, sizeof rows[1].chave, "row:\"special\"\\[1]");
  snprintf(rows[1].titulo, sizeof rows[1].titulo, "Special Row");
  rows[1].ini = 20; rows[1].n = 5;
  snprintf(rows[2].chave, sizeof rows[2].chave, "continue_watching");
  snprintf(rows[2].titulo, sizeof rows[2].titulo, "Continue Watching");
  rows[2].ini = 0; rows[2].n = 20;
  cat_definir_tudo(gItems, 30, rows, 3);
  sincronizarFileiras();
  foco.fileira = 0; foco.coluna = 0;
  cwMenuFechar(1);
  int newCw = findRow("continue_watching");
  CHECK(newCw == 2 && foco.fileira == newCw && foco.coluna == 2,
        "T277 cwMenuFechar restores focus by row key after row reorder");

  // T277: 17th+ removal after CW_REMOVIDOS_MAX (16) still triggers sincronizarFileiras().
  resetGlobals();
  seedHome();
  for (int i = 0; i < CW_REMOVIDOS_MAX; i++) {
    char id[32];
    snprintf(id, sizeof id, "tt%04d", 100 + i);
    cwAnotarRemovido(id);
  }
  sincronizarFileiras();
  // Remove the 17th item (index 16 = tt0116) WITHOUT changing cat_revisao().
  cwAnotarRemovido("tt0116");
  sincronizarFileiras();
  cw = findRow("continue_watching");
  int stillThere = 0;
  for (int c = 0; cw >= 0 && c < fileiras[cw].n; c++) {
    const CatItem *it = cat_item(fileiraItemIndice(&fileiras[cw], c));
    if (it && !strcmp(it->imdb, "tt0116")) stillThere = 1;
  }
  CHECK(!stillThere, "T277 17th CW removal triggers row rebuild even without cat_revisao bump");
}
#endif

int main(void) {
  const char *esperado = getenv("NUVIO_DADOS");
  assert(esperado && esperado[0]);
  dados_iniciar(".");
  if (strcmp(dados_dir(), esperado)) {
    fprintf(stderr, "ABORT: dados_dir()=%s != NUVIO_DADOS=%s\n", dados_dir(), esperado);
    return 1;
  }
  testT276HoldGuards();
  testT291FocusRestore();
  testT278SpecialRowKey();
  testT292PosterExpansion();
  testT293SessionReset();
#ifdef NV_TPK_NUVIO_HOME
  testT253T277CwMenu();
#endif
  printf("SUMMARY: %d failure(s)\n", failures);
  return failures ? 1 : 0;
}
