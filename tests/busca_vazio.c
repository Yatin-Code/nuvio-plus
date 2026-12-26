// Search empty state: "nothing found" only after the request settles.
//
// The old screen wrote "Nenhum titulo recebido" on the second typed key, before
// any add-on answered. This test drives the real busca.c state machine through
// the debounce and the worker lifetime, with discovery calls redirected to
// controllable stubs (see tests/busca_vazio.sh).
#include "busca.h"
#include "catalogo.h"
#include "dados.h"
#include "ajustes.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

// --- discovery stubs ---------------------------------------------------------
static int  nAlvos = 2;
static int  chegou;
static int  buscando;
static int  nBuscar;
static char ultimoTermo[96];

void teste_desc_buscar(const char *t) {
  if (t && !strcmp(t, ultimoTermo)) return;   // real desc_buscar is idempotent
  nBuscar++;
  snprintf(ultimoTermo, sizeof ultimoTermo, "%s", t ? t : "");
}
int teste_desc_busca_n_alvos(void) { return nAlvos; }
int teste_desc_busca_alvo_n(int a, const char *t) { (void)a; (void)t; return 0; }
int teste_desc_busca_alvo_item(int a, int i, CatItem *d) { (void)a; (void)i; (void)d; return 0; }
const char *teste_desc_busca_alvo_titulo(int a) { (void)a; return "Filmes"; }
const char *teste_desc_busca_alvo_addon(int a) { (void)a; return "Addon"; }
int teste_desc_busca_alvo_nuvio(int a) { (void)a; return 0; }
int teste_desc_busca_n_fontes(void) { return 1; }
int teste_desc_busca_base_oculta(const char *b) { (void)b; return 0; }
int teste_desc_busca_n(const char *t) { (void)t; return 0; }
int teste_desc_busca_chegou(const char *t) {
  return chegou && t && !strcmp(t, ultimoTermo);
}
int teste_desc_buscando(void) { return buscando; }

// --- helpers -----------------------------------------------------------------
static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  busca_evento(&e);
}
static int estado(char *t1, size_t n1, char *t2, size_t n2) {
  return busca_teste_estado_vazio(t1, n1, t2, n2);
}

int main(void) {
  // T352 native boundary checks.
  {
    char t1[512], t2[512];
    assert(busca_iniciar() == 1);
    tecla(SDLK_z);
    tecla(SDLK_z);
    assert(estado(t1, sizeof t1, t2, sizeof t2) == 1 && nBuscar == 0);
    busca_definir_consulta("z");
    busca_atualizar(1.0f / 60.0f, SDL_GetTicks() + 400u);
    assert(strcmp(busca_consulta(), "z") == 0 && estado(t1, sizeof t1, t2, sizeof t2) == 0);
    assert(nBuscar == 0 && ultimoTermo[0] == '\0');
    busca_encerrar();
    nBuscar = 0;
    ultimoTermo[0] = '\0';
  }
  char t1[512], t2[512], inicio1[512];
  Uint32 agora;

  assert(busca_iniciar() == 1);
  assert(strcmp(busca_consulta(), "") == 0);

  // 1) Campo vazio: convite para digitar, nunca "nada encontrado".
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 0);
  snprintf(inicio1, sizeof inicio1, "%s", t1);
  assert(t1[0] && t2[0]);

  // 2) Duas letras, ainda dentro do debounce: esta buscando, nao "sem resultado".
  tecla(SDLK_z);
  tecla(SDLK_z);
  assert(!strcmp(busca_consulta(), "zz"));
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 1);
  assert(strcmp(t1, inicio1) != 0);
  assert(!strstr(t1, "zz"));   // o texto de "nada encontrado" carrega o termo

  // 3) O debounce vence e o pedido sai. Sem resposta ainda: continua buscando.
  agora = SDL_GetTicks() + 400u;
  busca_atualizar(1.0f / 60.0f, agora);
  assert(nBuscar == 1 && !strcmp(ultimoTermo, "zz"));
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 1);

  // 4) O primeiro alvo responde vazio, mas os fios ainda tem alvos na fila:
  //    o vazio continua sendo "buscando", nao "nada encontrado".
  chegou = 1;
  buscando = 1;
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 1);

  // 5) Todos recolheram: agora sim o texto assentado, com o termo buscado.
  buscando = 0;
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 2);
  // English uses the official 1.4.9 release copy; other languages name the term.
  if (ajustes_idioma_ingles()) {
    assert(!strcmp(t1, "No Results") && !strcmp(t2, "Try searching with different keywords"));
  } else assert(strstr(t1, "zz"));
  assert(t2[0] && strcmp(t2, t1) != 0);

  // 6) Sem alvo remoto (busca local apenas) o filtro ja rodou na hora: o vazio
  //    pode aparecer sem esperar resposta que nunca viria.
  nAlvos = 0;
  chegou = 0;
  busca_definir_consulta("qq");
  assert(estado(t1, sizeof t1, t2, sizeof t2) == 2);
  if (ajustes_idioma_ingles()) assert(!strcmp(t1, "No Results"));
  else assert(strstr(t1, "qq"));

  puts("OK busca_vazio");
  return 0;
}
