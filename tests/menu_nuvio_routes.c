// Verify order and visibility without a window or live data.
#define NV_TPK_NUVIO_HOME
#include "../src/menu.c"
#include <assert.h>

static int mostraAgenda = 1;
static int mostraDescobrir;
int ajustes_menu_agenda(void) { return mostraAgenda; }
int ajustes_local_descobrir(void) { return mostraDescobrir; }
int ajustes_menu_topo(void) { return 0; }
int ajustes_rail_moderna(void) { return 0; }
int ajustes_home_layout(void) { return HOME_LAYOUT_MODERNA; }
int ajustes_home_layout_classico_oficial(void) { return 0; }
int ajustes_home_layout_grid_oficial(void) { return 0; }
int app_na_home(void) { return 1; }
int vertudo_aberta(void) { return 0; }
int ajustes_menu_explorar(void) { return 1; }
int ajustes_menu_guia(void) { return 1; }
int ajustes_menu_perfil(void) { return 1; }

static void confere(const int *esperado, int total) {
  int pos = 0;
  assert(menu_nuvio_sidebar());
  for (size_t i = 0; i < sizeof nuvioRotas / sizeof *nuvioRotas; ++i) {
    int rota = nuvioRotas[i];
    if (mostra(rota)) {
      assert(pos < total && rota == esperado[pos]);
      ++pos;
    }
  }
  assert(pos == total && visiveis() == total);
  for (int i = 0; i < total; ++i) {
    assert(nuvioRotaVizinha(esperado[i], 1) == (i < total - 1 ? esperado[i + 1] : -1));
    assert(nuvioRotaVizinha(esperado[i], -1) == (i > 0 ? esperado[i - 1] : -1));
  }
}

int main(void) {
  const int padrao[] = {MENU_INICIO, MENU_BUSCAR, MENU_BIBLIOTECA, MENU_AGENDA, MENU_AJUSTES};
  const int semAgenda[] = {MENU_INICIO, MENU_BUSCAR, MENU_BIBLIOTECA, MENU_AJUSTES};
  const int comDescobrir[] = {MENU_INICIO, MENU_EXPLORAR, MENU_BUSCAR, MENU_BIBLIOTECA, MENU_AGENDA, MENU_AJUSTES};
  confere(padrao, 5);
  mostraAgenda = 0;
  confere(semAgenda, 4);
  mostraAgenda = mostraDescobrir = 1;
  confere(comDescobrir, 6);
  puts("Nuvio sidebar routes: PASS");
  return 0;
}
