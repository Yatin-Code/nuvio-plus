// Regressao com IDs e metadados sinteticos, nao reproducao dos dados da TV.
// Inclui a montagem real; nao precisa de GL, rede ou dados pessoais.
#ifndef BIB_FONTE
#define BIB_FONTE "../src/biblioteca.c"
#endif
#include BIB_FONTE
#include <assert.h>
#include <time.h>

static CatItem catalogoTeste[127];
static int catalogoN = 127;
static int ocultar;
int cat_n(void) { return catalogoN; }
int cat_visto(const CatItem *item) {
  return item && item->imdb[0] == 't' && atoi(item->imdb + 2) % 2 == 0;
}
const char *i18n(const char *s) { return s; }
const CatItem *cat_item(int i) { return i >= 0 && i < 127 ? &catalogoTeste[i] : NULL; }
int cat_indice_por_imdb(const char *id) {
  for (int i = 0; i < 127; i++)
    if (salvos_mesmo_titulo(id, catalogoTeste[i].imdb)) return i;
  return -1;
}
int ajustes_ocultar_nao_lancados(void) { return ocultar; }
int ajustes_idioma_ingles(void) { return 1; }
void ajustes_area_conteudo(float e, float d, float *x, float *w) {
  if (x) *x = e;
  if (w) *w = 1920 - e - d;
}
int perfis_ativo(void) { return 1; }
static int fonteBib = AJ_SALVOS_LOCAL, extraLocal;
int ajustes_fonte_biblioteca(void) { return fonteBib; }
float gfx_escala_tela_txt(void) { return 1.0f; }
float gfx_escala_txt(void) { return 1.0f; }
float gfx_poster_k(void) { return 1.0f; }
int lst_n(void) { return 0; }
int lst_itens_n(void) { return 0; }
char *dados_ler(const char *nome) {
  char b[2048] = "";
  if (strcmp(nome, "salvos-p1.txt")) return NULL;
  // 9 locais ja no catalogo, 3 fora; 1 dos de fora tem meta.
  for (int i = 0; i < 12; i++) {
    int id = i < 9 ? i : 118 + i;
    size_t k = strlen(b);
    snprintf(b + k, sizeof b - k, "tt%07d\tmovie\t0\t0\t%s\t\tLocal %d\n",
             id, i == 9 ? "2020" : "", i);
  }
  return strdup(b);
}
int dados_gravar(const char *n, const char *s) { (void)n; (void)s; return 1; }
int dados_apagar(const char *n) { (void)n; return 1; }

static void confereFonte(int esperado, int total) {
  reconstruir();
  assert(totalModo == total && nFiltro == esperado && nCelulas == esperado);
}
static void confere(int esperado) {
  reconstruir();
  int esperadoSalvos = fonteBib == AJ_SALVOS_LOCAL ? 129 + extraLocal
                        : (tipo == TIPO_FILME ? 8 : tipo == TIPO_SERIE ? 118 : 126);
  int total = modo == MODO_SALVOS ? esperadoSalvos
                                  : (tipo == TIPO_FILME ? 8 : tipo == TIPO_SERIE ? 118 : 126);
  assert(contaModo[MODO_SALVOS] == esperadoSalvos);
  assert(contaModo[MODO_NUVEM] == 126);
  assert(totalModo == total && nFiltro == esperado && nCelulas == esperado);
  int navegaveis = 0;
  for (int r = BIB_FIL_GRADE; r < foco.nFileiras; r++) navegaveis += foco.nColunas[r];
  assert(navegaveis == esperado);
  char num[16], esperadoNum[16];
  textoModo(MODO_SALVOS, num, sizeof num);
  snprintf(esperadoNum, sizeof esperadoNum, "%d", esperadoSalvos);
  assert(!strcmp(num, esperadoNum));
  printf("fixture: Salvos=%s grade=%d navegaveis=%d ocultar=%d tipo=%d exibicao=%d\n",
         num, nFiltro, navegaveis, ocultar, tipo, exibicao);
}

int main(void) {
  // 126 titulos unicos do catalogo, mais uma copia de episodio.
  // 7 deles com meta; 8 filmes ao todo. Os numeros nao sao dados da TCL.
  for (int i = 0; i < 126; i++) {
    snprintf(catalogoTeste[i].imdb, sizeof catalogoTeste[i].imdb, "tt%07d", i);
    snprintf(catalogoTeste[i].tipo, sizeof catalogoTeste[i].tipo, "%s", i < 8 ? "movie" : "series");
    catalogoTeste[i].naLista = 1;
    catalogoTeste[i].listaFontes = 7; // Fixture belongs to all three sources.
    catalogoTeste[i].naColecao = 1;
    snprintf(catalogoTeste[i].genero, sizeof catalogoTeste[i].genero,
             "%s", i % 2 ? "Comedy" : "Drama");
    if (i < 7) strcpy(catalogoTeste[i].meta, "2020");
  }
  catalogoTeste[126] = catalogoTeste[125];
  strcat(catalogoTeste[126].imdb, ":1:2");
  salvos_iniciar();
  modo = MODO_SALVOS; tipo = TIPO_TODOS;

  // P1: so a fonte LOCAL/NUVIO recebe os salvos locais. Com Trakt/Simkl
  // efetivos eles nao entram na aba nem contam, nem no painel de Salvos.
  fonteBib = AJ_SALVOS_TRAKT;
  confere(126);
  { SalvosEntrada u[140]; int n = salvos_uniao(u, (int)(sizeof u / sizeof u[0]));
    int locais = 0, k;
    for (k = 0; k < n; k++) if (u[k].local >= 0) locais++;
    assert(n == 126 && locais == 0 && salvos_n() == 12); } // Hidden here, still persisted.
  fonteBib = AJ_SALVOS_SIMKL;
  confere(126);
  fonteBib = AJ_SALVOS_LOCAL;

  ocultar = 0; confere(129);
  ocultar = 1; confere(129);
  exibicao = VIS_LISTA; confere(129);
  tipo = TIPO_FILME; confere(11);
  tipo = TIPO_SERIE; confere(118);
  tipo = TIPO_TODOS;

  // Mesmo criterio da Home: desconhecido/passado/ano atual ficam; futuro sai.
  time_t agora = time(NULL);
  struct tm tmv;
  assert(gmtime_r(&agora, &tmv));
  char atual[16], futuro[32];
  snprintf(atual, sizeof atual, "%d", tmv.tm_year + 1900);
  snprintf(futuro, sizeof futuro, "%d · 120 min", tmv.tm_year + 1901);
  const char *metas[] = { "", "2020", atual, "Sem data", "99999", futuro };
  CatItem local = {0};
  strcpy(local.imdb, "tt7770001");
  strcpy(local.tipo, "movie");
  for (int i = 0; i < 6; i++) {
    strcpy(catalogoTeste[7].meta, metas[i]);
    strcpy(local.meta, metas[i]);
    salvos_definir(&local, 0);
    assert(salvos_definir(&local, 1));
    extraLocal = 1;
    for (exibicao = VIS_CARTAZ; exibicao <= VIS_LISTA; exibicao++) {
      modo = MODO_SALVOS;
      ocultar = 1; confere(i == 5 ? 127 + extraLocal : 129 + extraLocal);
      ocultar = 0; confere(129 + extraLocal);
      modo = MODO_NUVEM;
      ocultar = 1; confere(i == 5 ? 125 : 126);
      ocultar = 0; confere(126);
    }
  }
  modo = MODO_SALVOS; exibicao = VIS_LISTA;
  ocultar = 0; confere(130);
  tipo = TIPO_FILME; confere(12);
  tipo = TIPO_SERIE; confere(118);
#ifdef NV_TPK_NUVIO_HOME
  // Facets follow active membership; an unrelated catalog title cannot add
  // genres or years to Saved. Empty/in-flight metadata does not erase a saved
  // picker choice.
  tipo = TIPO_TODOS; modo = MODO_SALVOS; filtroGenero[0] = 0; filtroAno = 0;
  snprintf(catalogoTeste[120].genero, sizeof catalogoTeste[120].genero, "Unrelated");
  snprintf(catalogoTeste[120].meta, sizeof catalogoTeste[120].meta, "1999");
  catalogoTeste[120].naLista = 0;
  catalogoTeste[120].listaFontes = 0;
  atualizarOpcoesFiltros();
  { int temGenero = 0, temAno = 0;
    for (int i = 1; i < nOpcoesGenero; i++) if (!strcmp(opcoesGenero[i], "Unrelated")) temGenero = 1;
    for (int i = 1; i < nOpcoesAno; i++) if (opcoesAno[i] == 1999) temAno = 1;
    assert(!temGenero && !temAno); }
  snprintf(filtroGenero, sizeof filtroGenero, "Drama"); filtroAno = 2099;
  catalogoN = 0; atualizarOpcoesFiltros();
  assert(!strcmp(filtroGenero, "Drama") && filtroAno == 2099);
  catalogoN = 127;
  catalogoTeste[120].naLista = 1;
  catalogoTeste[120].listaFontes = 7;
  snprintf(catalogoTeste[120].genero, sizeof catalogoTeste[120].genero, "Drama");
  catalogoTeste[120].meta[0] = 0;
  modo = MODO_SALVOS; pickSel = BIB_PICK_VISTO;
  assert(pickerCount() == 5);
  modo = MODO_LISTAS; clampPickerSelection();
  assert(pickerCount() == 3 && pickSel == 2);
  modo = MODO_SALVOS; clampPickerSelection();
  assert(pickerCount() == 5 && pickSel == 2);
  // The Nuvio-only Watched picker uses the authoritative title-level history
  // predicate. The fixture marks alternating IDs watched, so it can detect
  // accidental filtering by progress or by episode row.
  modo = MODO_NUVEM; tipo = TIPO_TODOS; filtroVisto = 0; filtroAno = 0; filtroGenero[0] = 0; reconstruir();
  assert(nFiltro == 126);
  snprintf(filtroGenero, sizeof filtroGenero, "Drama"); filtroAno = 0;
  reconstruir(); assert(nFiltro == 63);
  filtroAno = 2020; reconstruir(); assert(nFiltro == 4);
  filtroGenero[0] = 0; reconstruir(); assert(nFiltro == 7);
  filtroAno = 0;
  filtroVisto = 1; reconstruir(); assert(nFiltro == 63);
  filtroVisto = 2; reconstruir(); assert(nFiltro == 63);
  filtroVisto = 0; filtroGenero[0] = 0; filtroAno = 0; reconstruir();
  assert(foco.nColunas[BIB_FIL_PICK] == 2);
  assert(foco.nColunas[BIB_FIL_PICK2] == 3);
  pickSel = BIB_PICK_VISTO; abrirPickerOverlay();
  assert(pickerOverlayAberto && pickerOverlayIndice == 0);
  eventoPickerOverlay(SDLK_DOWN);
  assert(pickerOverlayIndice == 1);
  eventoPickerOverlay(SDLK_AC_BACK);
  assert(!pickerOverlayAberto && filtroVisto == 0);
  abrirPickerOverlay();
  eventoPickerOverlay(SDLK_DOWN);
  eventoPickerOverlay(SDLK_RETURN);
  assert(!pickerOverlayAberto && filtroVisto == 1 && nFiltro == 63);
  { const char *rot, *val;
    pickerTexto(BIB_PICK_GENERO, &rot, &val);
    assert(!strcmp(rot, i18n("Genre")) && !strcmp(val, i18n("Todos")));
    pickerTexto(BIB_PICK_ANO, &rot, &val);
    assert(!strcmp(rot, i18n("Ano")) && !strcmp(val, i18n("Todos")));
    pickerTexto(BIB_PICK_VISTO, &rot, &val);
    assert(!strcmp(rot, "Assistido") && !strcmp(val, i18n("Assistido"))); }
#endif
  // Open-list actions share the first picker animation slots, with the row-0
  // focus map used by eventoAberta. Other screens retain their picker mapping.
  temAberta = 1; modo = MODO_LISTAS; foco.fileira = 0; foco.coluna = 1;
  assert(pickerFocado(1) && !pickerFocado(0) && !pickerFocado(2));
  temAberta = 0; modo = MODO_SALVOS;
#ifdef NV_TPK_NUVIO_HOME
  foco.fileira = BIB_FIL_PICK2; foco.coluna = BIB_PICK_VISTO - BIB_PICK_GENERO;
  assert(pickerFocado(BIB_PICK_VISTO));
#else
  foco.fileira = BIB_FIL_PICK; foco.coluna = BIB_PICK_EXIB;
  assert(pickerFocado(BIB_PICK_EXIB));
#endif
  // T306: Up from the first picker row returns to the selected view tab.
  for (modo = MODO_SALVOS; modo < BIB_N_MODOS; modo++) {
    foco.fileira = BIB_FIL_PICK; foco.coluna = pickSel = 1;
    pediuRelogio = 0;
    subirDoPicker();
#ifdef NV_TPK_NUVIO_HOME
    assert(foco.fileira == BIB_FIL_MODO && foco.coluna == modo);
    assert(!pediuRelogio && pickSel == 1);
#else
    assert(pediuRelogio && foco.fileira == BIB_FIL_PICK);
#endif
  }
  puts("biblioteca filtro: PASS (regressao sintetica; sem prova da TV)");
  return 0;
}
