// Headless check of the opt-in stock Nuvio Home sidebar: D-pad order, fixed
// rail geometry, Right and Back restore content focus, OK activates a route.
// Draw code is never called, so no
// GL window is needed. Compiled with -DNV_TPK_NUVIO_HOME.
#define home_streaming_barra stub_barra
#define col_folder stub_folder
#define ajustes_home_layout nuvio_test_layout
#define ajustes_menu_topo nuvio_test_topo
#define ajustes_rail_recolhida nuvio_test_recolhida
#define ajustes_rail_moderna nuvio_test_modern_sidebar
#define ajustes_pilula_escondida nuvio_test_pilula
#define ajustes_home_layout_classico_oficial nuvio_test_classico
#define ajustes_home_layout_grid_oficial nuvio_test_grid
#define perfis_item_ativo nuvio_test_perfil
#define ajustes_local_descobrir nuvio_test_discover
#define app_na_home nuvio_test_home
#define ajustes_menu_explorar nuvio_test_sim
#define ajustes_menu_guia nuvio_test_sim
#define ajustes_menu_agenda nuvio_test_agenda
#define ajustes_menu_perfil nuvio_test_sim
#include "../src/menu.c"
#include <assert.h>
#include <stdio.h>

int stub_barra(const int **p) { static const int v[4] = {0, 1, 2, 3}; if (p) *p = v; return 4; }
const ColFolder *stub_folder(int i) {
  static ColFolder f[4];
  snprintf(f[i & 3].title, sizeof f[i & 3].title, "Service %d", i & 3);
  return &f[i & 3];
}
static int layoutTeste = HOME_LAYOUT_MODERNA, topoTeste, recolhidaTeste, naHomeTeste = 1;
int nuvio_test_layout(void) { return layoutTeste; }
int nuvio_test_topo(void) { return topoTeste; }
static int compactaTeste, classicoTeste, gridTeste, discoverTeste, agendaTeste;
static int pilulaTeste;
int nuvio_test_pilula(void) { return pilulaTeste; }
int nuvio_test_agenda(void) { return agendaTeste; }
int nuvio_test_discover(void) { return discoverTeste; }
int nuvio_test_recolhida(void) { return recolhidaTeste; }
int nuvio_test_modern_sidebar(void) { return compactaTeste; }
int nuvio_test_classico(void) { return classicoTeste; }
int nuvio_test_grid(void) { return gridTeste; }
const ContaPerfil *nuvio_test_perfil(void) {
  static const ContaPerfil perfil = { .nome = "Example profile" };
  return &perfil;
}
int nuvio_test_sim(void) { return 1; }
int nuvio_test_home(void) { return naHomeTeste; }

static void tecla(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  menu_evento(&e);
}
static void rodar(int n) {
  for (int j = 0; j < n; j++) menu_atualizar(1.0f / 60, 1000 + 16 * j);
}

int main(void) {
  float borda;
  assert(menu_nuvio_home());
  assert(!mostra(MENU_EXPLORAR) && !mostra(MENU_GUIA) &&
         !mostra(MENU_AGENDA) && !mostra(MENU_PERFIL));
  assert(mostra(MENU_INICIO) && mostra(MENU_BUSCAR) &&
         mostra(MENU_BIBLIOTECA) && mostra(MENU_AJUSTES));
  // With Calendar hidden, the rail has the four core entries.
  { int ordem[4] = { MENU_INICIO, MENU_BUSCAR, MENU_BIBLIOTECA, MENU_AJUSTES };
    for (int k = 0; k < 4; k++) assert(mostra(ordem[k])); }

  { int visiveisNuvio = 0;
    for (int d = 0; d < MENU_N; d++) if (mostra(d)) visiveisNuvio++;
    assert(visiveisNuvio == 4);
  }
  assert(!mostra(MENU_EXPLORAR) && !mostra(MENU_GUIA) &&
         !mostra(MENU_AGENDA) && !mostra(MENU_PERFIL));

  menu_iniciar();
  rodar(30);
  borda = menu_barra_borda();
  assert(fabsf(borda - 144.0f) < 0.01f);   // --legacy-sidebar-rail-width

  // Left from the poster (home_LAYOUT side) is handled before entering here;
  // from the rail, Down walks the four stock entries without wrapping.
  menu_abrir();
  assert(menu_aberto());
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_DOWN); assert(linha == MENU_BIBLIOTECA);
  tecla(SDLK_DOWN); assert(linha == MENU_AJUSTES);
  tecla(SDLK_DOWN); assert(linha == MENU_AJUSTES);
  tecla(SDLK_UP);   assert(linha == MENU_BIBLIOTECA);
  rodar(90);
  assert(fabsf(menu_barra_borda() - 392.0f) < 0.01f);  // expanded width

  // Right restores content focus while Library is highlighted.
  tecla(SDLK_RIGHT);
  assert(!menu_aberto() && menu_escolheu() == 0);
  assert(menu_destino() == MENU_INICIO && !menu_mudou_destino());
  rodar(90);

  // Back closes without choosing, so the previously focused poster keeps its
  // row/column and the Home scroll position is untouched.
  menu_abrir();
  tecla(SDLK_DOWN);
  tecla(SDLK_AC_BACK);
  assert(!menu_aberto() && menu_escolheu() == 0 && !menu_pediu_sair_home());
  rodar(90);

  menu_abrir();
  tecla(SDLK_DOWN);
  tecla(SDLK_RETURN);
  assert(!menu_aberto() && menu_escolheu() && menu_mudou_destino());
  assert(menu_destino() == MENU_BUSCAR);
  menu_definir_destino(MENU_INICIO);

  menu_abrir_por_voltar();
  tecla(SDLK_AC_BACK);
  assert(!menu_aberto() && menu_escolheu() == 0 && menu_pediu_sair_home());
  assert(!menu_pediu_sair_home());
  rodar(90);
  recolhidaTeste = 1;
  assert(menu_barra_borda() == 0.0f);
  recolhidaTeste = 0;

  // 01.2 expanded/collapsed animation: the 1.4.9 rail uses the 350ms width
  // ramp recorded from components-07.css in menu.c; the pill/focus indicator
  // cannot be compared to official (no official expanded capture exists), so
  // only the settled widths and a mid-ramp width are verified here.
  assert(fabsf(menu_barra_borda() - 144.0f) < 0.01f);
  menu_abrir();
  rodar(10);
  { float meio = menu_barra_borda();
    assert(meio > 144.0f && meio < 392.0f); }
  rodar(60);
  assert(fabsf(menu_barra_borda() - 392.0f) < 0.01f);
  tecla(SDLK_AC_BACK);
  rodar(60);
  assert(fabsf(menu_barra_borda() - 144.0f) < 0.01f);
  puts("nuvio rail 144/392 width ramp: ok");

  // The official compact preference applies on both layouts. Its floating
  // panel never moves the home destination or takes horizontal focus on close.
  compactaTeste = 1;
  menu_iniciar();
  assert(!menu_nuvio_home() && menu_nuvio_sidebar());
  assert(!mostra(MENU_GUIA) && menu_barra_borda() == 0.0f);
  menu_abrir();
  rodar(60);
  assert(fabsf(menu_barra_borda() - 444.0f) < 0.01f);
  tecla(SDLK_UP); assert(linha == MENU_RODAPE);
  tecla(SDLK_UP); assert(linha == MENU_RODAPE);
  tecla(SDLK_DOWN); assert(linha == MENU_INICIO);
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_RIGHT); assert(!menu_aberto() && menu_destino() == MENU_INICIO);
  assert(!menu_escolheu());
  menu_abrir();
  tecla(SDLK_UP);
  tecla(SDLK_RETURN);
  assert(menu_pediu_trocar() && menu_destino() == MENU_INICIO);
  discoverTeste = 1;
  menu_abrir();
  tecla(SDLK_DOWN); assert(linha == MENU_EXPLORAR);
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_DOWN); assert(linha == MENU_BIBLIOTECA);
  tecla(SDLK_AC_BACK);
  discoverTeste = 0;
  agendaTeste = 1;
  menu_abrir();
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_DOWN); assert(linha == MENU_BIBLIOTECA);
  tecla(SDLK_DOWN); assert(linha == MENU_AGENDA);
  tecla(SDLK_RETURN);
  assert(!menu_aberto() && menu_escolheu() && menu_mudou_destino());
  assert(menu_destino() == MENU_AGENDA);
  menu_definir_destino(MENU_INICIO);
  agendaTeste = 0;
  layoutTeste = HOME_LAYOUT_PADRAO; classicoTeste = 1;
  assert(menu_nuvio_sidebar() && !mostra(MENU_GUIA));
  compactaTeste = 0;
  assert(menu_nuvio_home());
  classicoTeste = 0;

  // Grid respects modernSidebar: its default fixed sidebar keeps the 144px
  // rail, while the modern preference shows the floating Home control. Both
  // paths keep remote navigation and return-to-content behavior.
  gridTeste = 1; layoutTeste = HOME_LAYOUT_PADRAO;
  (void)menu_escolheu();  // consume the preceding profile-choice fixture
  menu_iniciar();
  assert(menu_nuvio_home() && !menuNuvioCompacto() && menu_nuvio_sidebar());
  assert(fabsf(menu_barra_borda() - 144.0f) < 0.01f);
  menu_abrir(); rodar(60);
  assert(fabsf(menu_barra_borda() - 392.0f) < 0.01f);
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_RIGHT); assert(!menu_aberto() && menu_destino() == MENU_INICIO);
  assert(!menu_escolheu());
  rodar(90);
  menu_abrir(); tecla(SDLK_DOWN); tecla(SDLK_AC_BACK);
  assert(!menu_aberto() && menu_destino() == MENU_INICIO && !menu_escolheu());

  compactaTeste = 1;
  menu_iniciar();
  assert(!menu_nuvio_home() && menuNuvioCompacto() && menu_nuvio_sidebar());
  assert(menu_barra_borda() == 0.0f);
  menu_abrir(); rodar(60);
  assert(fabsf(menu_barra_borda() - 444.0f) < 0.01f);
  tecla(SDLK_DOWN); assert(linha == MENU_BUSCAR);
  tecla(SDLK_RIGHT); assert(!menu_aberto() && menu_destino() == MENU_INICIO);
  rodar(90);
  menu_abrir(); tecla(SDLK_DOWN); tecla(SDLK_AC_BACK);
  assert(!menu_aberto() && menu_destino() == MENU_INICIO && !menu_escolheu());
  compactaTeste = 0;
  gridTeste = 0;

  // Other layouts and the top bar keep the established menu untouched.
  layoutTeste = HOME_LAYOUT_PADRAO;
  assert(!menu_nuvio_home() && mostra(MENU_GUIA));
  layoutTeste = HOME_LAYOUT_DINAMICA;
  assert(!menu_nuvio_home() && mostra(MENU_PERFIL));
  layoutTeste = HOME_LAYOUT_MODERNA; topoTeste = 1;
  assert(!menu_nuvio_home()); topoTeste = 0;
  naHomeTeste = 0;
  agendaTeste = 1;
  assert(!menu_nuvio_home() && mostra(MENU_AGENDA));

  // T192 (sidebarHideFloatingPill.test.mjs): com a rail moderna o ajuste vira
  // "Hide Floating Pill" — some so a pilula fechada, o painel fica; fora da
  // rail moderna o ajuste segue recolhendo a rail fixa legada.
  naHomeTeste = 1; agendaTeste = 0;
  compactaTeste = 1; pilulaTeste = 0;
  assert(menuNuvioCompacto() && !menu_nuvio_pilula_escondida());  // pilula mostrada
  pilulaTeste = 1;
  assert(menu_nuvio_pilula_escondida());    // pilula removida, painel segue
  compactaTeste = 0;
  assert(!menu_nuvio_pilula_escondida());   // rail legada: nunca e a pilula
  compactaTeste = 1; pilulaTeste = 0;
  puts("ok hide floating pill: pilula some com a rail moderna, painel fica");

  puts("PASS nuvio sidebar: stock order, 144/392px rail, Right and Back return, OK selects");
  return 0;
}
