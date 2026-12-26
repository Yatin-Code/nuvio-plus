// Coverage-17 R14 / T350 / T352: native search state machine against
// reference-js/ui/screens/search/*.test.mjs (pending skeletons, stale answers,
// clear/IME blur, focus restoration). Built like tests/busca_vazio.sh with
// discovery calls redirected to controllable stubs.
#include "busca.h"
#include "catalogo.h"
#include "dados.h"
#include "ajustes.h"
#include "sistexto.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

// --- discovery stubs ---------------------------------------------------------
#define NALVOS 2
static int  nBuscar, nCancel;
static char ultimoTermo[96];
static char termoResp[96];
static int  respondeu[NALVOS], nPorAlvo, buscando;

void teste_desc_buscar(const char *t) {
  if (!t) return;
  if (!strcmp(t, ultimoTermo)) return;   // real desc_buscar is idempotent
  nBuscar++;
  if (!t[0]) nCancel++;
  snprintf(ultimoTermo, sizeof ultimoTermo, "%s", t);
}
int teste_desc_busca_n_alvos(void) { return NALVOS; }
int teste_desc_busca_alvo_n(int a, const char *t) {
  return (a >= 0 && a < NALVOS && respondeu[a] && !strcmp(t, termoResp)) ? nPorAlvo : 0;
}
int teste_desc_busca_alvo_item(int a, int i, CatItem *d) {
  memset(d, 0, sizeof *d);
  snprintf(d->imdb, sizeof d->imdb, "tt%02d%02d%s", a, i, termoResp);
  snprintf(d->titulo, sizeof d->titulo, "Xxx %d %d", a, i);
  snprintf(d->tipo, sizeof d->tipo, "movie");
  return 1;
}
const char *teste_desc_busca_alvo_titulo(int a) { (void)a; return "Filmes"; }
const char *teste_desc_busca_alvo_addon(int a) { (void)a; return "Addon"; }
int teste_desc_busca_alvo_nuvio(int a) { (void)a; return 0; }
int teste_desc_busca_n_fontes(void) { return 1; }
int teste_desc_busca_base_oculta(const char *b) { (void)b; return 0; }
int teste_desc_busca_n(const char *t) {
  int a, s = 0;
  for (a = 0; a < NALVOS; a++) s += teste_desc_busca_alvo_n(a, t);
  return s;
}
int teste_desc_busca_chegou(const char *t) {
  int a;
  if (strcmp(t, termoResp)) return 0;
  for (a = 0; a < NALVOS; a++) if (respondeu[a]) return 1;
  return 0;
}
int teste_desc_buscando(void) { return buscando; }

// --- helpers -----------------------------------------------------------------
static Uint32 base;
static void quadro(Uint32 ms) {
  busca_atualizar(1.0f / 60.0f, base + ms);
}
static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  busca_evento(&e);
}
static void digitar(const char *s) {
  for (int i = 0; s[i]; i++) {
    if (s[i] >= 'a' && s[i] <= 'z') tecla((SDL_Keycode)(SDLK_a + (s[i] - 'a')));
    else if (s[i] >= '0' && s[i] <= '9') tecla((SDL_Keycode)(SDLK_0 + (s[i] - '0')));
  }
}
static void resetar(void) {
  nBuscar = nCancel = 0;
  ultimoTermo[0] = termoResp[0] = 0;
  memset(respondeu, 0, sizeof respondeu);
  nPorAlvo = 0;
  buscando = 0;
  base = SDL_GetTicks();
}
static void responder(const char *t, int alvos, int porAlvo, int emAndamento) {
  snprintf(termoResp, sizeof termoResp, "%s", t);
  for (int a = 0; a < NALVOS; a++) respondeu[a] = a < alvos;
  nPorAlvo = porAlvo;
  buscando = emAndamento;
}
struct Estado { int painel, campo, rec, linha, col, nFil, esqueletos; };
static struct Estado estado(void) {
  struct Estado s;
  busca_teste_estado(&s.painel, &s.campo, &s.rec, &s.linha, &s.col, &s.nFil, &s.esqueletos);
  return s;
}
static int estadoVazio(void) {
  char t1[512], t2[512];
  return busca_teste_estado_vazio(t1, sizeof t1, t2, sizeof t2);
}
static int falhas;
static void confere(const char *o_que, int ok) {
  printf("  %-66s %s\n", o_que, ok ? "ok" : "FALHOU");
  if (!ok) falhas++;
}

int main(void) {
  { CatItem semente;
    memset(&semente, 0, sizeof semente);
    snprintf(semente.imdb, sizeof semente.imdb, "tt0000001");
    snprintf(semente.titulo, sizeof semente.titulo, "Base");
    snprintf(semente.tipo, sizeof semente.tipo, "movie");
    cat_definir(&semente, 1); }
  st_teste_ligar(0);
  resetar();

  puts("T352 pending display (renderRows / renderSkeletonRows):");
  assert(busca_iniciar() == 1);
  digitar("zz");
  { struct Estado s = estado();
    confere("2 skeletons while debounce pending, no query sent",
            s.esqueletos == 2 && nBuscar == 0 && estadoVazio() == 1); }
  quadro(400);
  { struct Estado s = estado();
    confere("debounce sent query, 2 skeletons still shown",
            s.esqueletos == 2 && nBuscar == 1 && !strcmp(ultimoTermo, "zz")); }
  responder("zz", 1, 1, 1);
  quadro(600);
  { struct Estado s = estado();
    confere("partial results keep 1 skeleton until all catalogs answer",
            s.nFil > 0 && s.esqueletos == 1); }
  responder("zz", NALVOS, 1, 0);
  quadro(800);
  { struct Estado s = estado();
    confere("all catalogs answered: 0 skeletons", s.esqueletos == 0 && s.nFil > 0); }
  busca_encerrar();

  puts("T352 empty state settles after the last catalog answers:");
  resetar();
  assert(busca_iniciar() == 1);
  digitar("qq");
  quadro(400);
  responder("qq", NALVOS, 0, 0);
  quadro(600);
  { struct Estado s = estado();
    char t1[512], t2[512];
    int v = busca_teste_estado_vazio(t1, sizeof t1, t2, sizeof t2);
    confere("No Results only after settle, no skeletons",
            s.esqueletos == 0 && s.nFil == 0 && v == 2 &&
            (ajustes_idioma_ingles() ? !strcmp(t1, "No Results") : strstr(t1, "qq") != NULL)); }
  busca_encerrar();

  puts("T352 undone edit cancels debounce without a request:");
  resetar();
  assert(busca_iniciar() == 1);
  digitar("ab");
  { struct Estado s = estado();
    confere("pending while editing 2 chars", s.esqueletos == 2 && nBuscar == 0); }
  tecla(SDLK_BACKSPACE);
  quadro(400);
  { struct Estado s = estado();
    confere("shortening to 1 char clears pending and sends nothing",
            s.esqueletos == 0 && nBuscar == 0 && estadoVazio() == 0); }
  busca_encerrar();

  puts("R14 older query finishes last (stale response guard):");
  resetar();
  assert(busca_iniciar() == 1);
  digitar("ab");
  quadro(400);
  responder("ab", NALVOS, 1, 1);
  quadro(600);
  digitar("c");
  quadro(650);
  responder("ab", NALVOS, 2, 1);   // stale "ab" answer arrives late
  quadro(850);
  { struct Estado s = estado();
    confere("stale 'ab' answer cannot paint the 'abc' screen; 1 skeleton over old rows",
            !strcmp(busca_consulta(), "abc") && s.esqueletos == 1 &&
            estadoVazio() == 1); }
  quadro(1200);
  confere("new query sent after debounce",
          nBuscar == 2 && !strcmp(ultimoTermo, "abc"));
  responder("abc", NALVOS, 0, 0);
  quadro(1400);
  { struct Estado s = estado();
    confere("settled empty 'abc' clears previous rows and skeletons",
            s.nFil == 0 && s.esqueletos == 0 && estadoVazio() == 2); }
  busca_encerrar();

  puts("T350 clear query / IME blur (clearSearchQuery):");
  st_teste_ligar(1);
  resetar();
  assert(busca_iniciar() == 1);
  { struct Estado s = estado();
    confere("Android-like test mode opens IME on the field",
            s.campo == 1 && st_estado() == ST_DIGITANDO); }
  tecla(SDLK_DOWN);
  { struct Estado s = estado();
    confere("DPAD_DOWN leaves field and dismisses IME",
            s.campo == 0 && st_estado() == ST_PARADO); }
  digitar("dune");
  quadro(400);
  buscando = 1;
  { struct Estado s = estado();
    confere("query sent before clearing", nBuscar == 1 && !strcmp(ultimoTermo, "dune") &&
            !strcmp(busca_consulta(), "dune")); }
  // Move to the bottom row, column 2 ("limpar") and activate it.
  for (int i = 0; i < 6; i++) tecla(SDLK_DOWN);
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  { struct Estado s = estado();
    confere("clear resets query, recent focus and cancels active search",
            !strcmp(busca_consulta(), "") && s.rec == 0 && nCancel == 1 &&
            s.esqueletos == 0 && estadoVazio() == 0); }
  busca_encerrar();
  st_teste_ligar(0);

  puts("T353 remembered column per row survives incremental results:");
  resetar();
  assert(busca_iniciar() == 1);
  digitar("zz");
  quadro(400);
  responder("zz", NALVOS, 4, 0);
  quadro(600);
  tecla(SDLK_TAB);
  { struct Estado s = estado();
    confere("focus entered results", s.painel == 1 && s.nFil >= 2); }
  tecla(SDLK_DOWN);
  for (int i = 0; i < 2; i++) tecla(SDLK_RIGHT);
  { struct Estado s = estado();
    confere("row 1 focused", s.linha == 1 && s.col == 2); }
  responder("zz", NALVOS, 5, 0);   // more items arrive for the same term
  quadro(800);
  { struct Estado s = estado();
    confere("incremental update keeps remembered column and focus",
            s.painel == 1 && s.linha == 1 && s.col == 2); }
  // R14: return from details restores term and focused card.
  tecla(SDLK_RETURN);
  { int idx = -1;
    assert(busca_pediu_abrir(&idx) == 1); }
  busca_iniciar();                 // app.c trocarTela(TELA_BUSCA) ao voltar
  { struct Estado s = estado();
    confere("return from detail restores query and results focus",
            !strcmp(busca_consulta(), "zz") && s.painel == 1 &&
            s.linha == 1 && s.col == 2); }
  // Sair da busca limpa a restauracao: proxima entrada comeca vazia.
  tecla(SDLK_AC_BACK);   // resultados -> teclado
  tecla(SDLK_AC_BACK);   // teclado -> sair
  assert(busca_quer_sair() == 1);
  busca_encerrar();
  assert(busca_iniciar() == 1);
  { struct Estado s = estado();
    confere("fresh entry after exit starts empty with no stale rows",
            !strcmp(busca_consulta(), "") && s.painel == 0 &&
            s.nFil == 0 && s.esqueletos == 0); }
  busca_encerrar();

  printf("search182_busca: %s\n", falhas ? "FALHOU" : "tudo ok");
  return falhas ? 1 : 0;
}
