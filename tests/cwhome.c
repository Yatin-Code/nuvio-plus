// O MENU DE CONTINUAR ASSISTINDO / A SEGUIR DA HOME (plano 02.12), SEM TELA.
//
// O web tem DOIS menus de pressao longa: o do cartaz de catalogo
// (getPosterHoldMenuOptions) e o do Continuar Assistindo
// (getContinueWatchingMenuOptions, Methods-06). Este teste cobre o segundo, que
// a home passou a abrir sem mudar o primeiro:
//
//   1. a ORDEM e o CONJUNTO das acoes num cartao pausado: detalhes, reproducao
//      manual, comecar do inicio, marcar como assistido, remover;
//   2. "Comecar do inicio" NAO existe no cartao "a seguir" (Methods-06:
//      `if (!item.isNextUp)`), e "Marcar como assistido" so quando o episodio
//      ja foi ao ar (`!isNextUp || hasAired !== false`);
//   3. "Reproduzir manualmente" so quando o automatico escolheria a fonte (com
//      "Escolher a fonte ao reproduzir" ligado a linha nao aparece);
//   4. as acoes de verdade: remover tira o card, marcar como assistido grava o
//      historico e tira o card, detalhes pede a pagina, inicio pede o toque e
//      arma a trava de retomada;
//   5. FOCO SEGURO: Voltar devolve o foco ao mesmo cartao; depois de remover, o
//      foco continua na fileira e dentro da janela nova (nunca num indice
//      solto);
//   6. o menu do CATALOGO nao muda: a fileira comum continua indo para
//      ctx_abrir.
//
//   bash tests/cwhome.sh
#include <assert.h>
// Duples do cache de arte do Codex (mesmos de tests/home_layout.c).
void cachearte_marcar_grupo(int grupo, const char *url, int variante, int essencial, int emUso) {
  (void)grupo; (void)url; (void)variante; (void)essencial; (void)emUso; }
void cachearte_limpar_referencias_grupo(int grupo) { (void)grupo; }
void cachearte_estatisticas_pedir(void) {}
void tex_cache_marcar_larg(int grupo, const char *url, float larg, int essencial, int emUso) {
  (void)grupo; (void)url; (void)larg; (void)essencial; (void)emUso; }
#include "../src/home.c"
// heroAquecerVizinhos (home_atualizar) pede a arte dos vizinhos: sem textura aqui.
unsigned long tex_hash_public(const char *c) { (void)c; return 0; }
GLuint tex_obter_hero_quente(const char *c) { (void)c; return 0; }
GLuint tex_obter_larg(const char *c, float w) { (void)c; (void)w; return 0; }
GLuint tex_obter_logo_larg_qualquer(const char *c, float w) { (void)c; (void)w; return 0; }
void marco(const char *m) { (void)m; }
void desc_sinopse_hero(const int *idx, int n) { (void)idx; (void)n; }
void desc_ocultar_vistos_atualizar(void) {}

int   perfis_ativo(void) { return 1; }
void legenda2_atualizar_offset_manual(int ms) { (void)ms; }
const char *addons_base_por_id(const char *id) { (void)id; return ""; }
const char *addons_nome_por_id(const char *id) { (void)id; return ""; }
int  tex_falhou(const char *u) { (void)u; return 0; }
int  tex_largura_fonte(const char *u) { (void)u; return 0; }
const char *tex_arquivo(const char *u) { (void)u; return NULL; }
int  player_aberto(void) { return 0; }
int  detail_aberto(void) { return 0; }
int  trailer_aberto(void) { return 0; }
int  trailer_tocando(void) { return 0; }
int  ctx_aberto(void) { return 0; }
static char ctxFileiraChave[192];
void ctx_abrir(int indice) { (void)indice; }
void ctx_fileira(const char *c, const char *t) {
  (void)t; snprintf(ctxFileiraChave, sizeof ctxFileiraChave, "%s", c ? c : ""); }
void ctx_dispensar_retomar(int on) { (void)on; }
void ctx_abrir_fileira(const char *c, const char *t) { (void)c; (void)t; }
void vertudo_abrir(const char *b, const char *t, const char *c, const char *ti) {
  (void)b; (void)t; (void)c; (void)ti;
}
void vertudo_colecao(const ColFolder *f) { (void)f; }
const char *i18n(const char *s) { return s; }
const char *idioma_mes_data(int mes, const char *nomePt) { (void)mes; return nomePt; }

// --- o que o menu toca e o resto da home nao linka -------------------------
int trakt_e_a_seguir(const char *id) { (void)id; return 0; }
int simkl_e_a_seguir(const char *id) { (void)id; return 0; }
// A remocao de verdade de descoberta.c: apaga a chave, carimba a remocao e tira
// a obra da fileira publicada.
int desc_tirar_continuar(const char *imdb, int temporada, int episodio) {
  (void)temporada; (void)episodio;
  prog_marcar_removido(imdb);
  return cat_tirar_continuar(imdb);
}
void desc_remontar_fileiras(void) {}
static char vistoId[64];
static int vistoMarcado, vistoChamadas;
int visto_destinos(void) { return 0; }
int visto_episodios(const char *imdb, const char *tipo, const VistoPar *pares,
                    int n, int visto, int destinos) {
  (void)tipo; (void)pares; (void)n; (void)destinos;
  snprintf(vistoId, sizeof vistoId, "%s", imdb); vistoMarcado = visto; vistoChamadas++;
  return 1;
}
int visto_titulo(const char *imdb, const char *tipo, const int *temp, int nt,
                 int visto, int destinos) {
  (void)tipo; (void)temp; (void)nt; (void)destinos;
  snprintf(vistoId, sizeof vistoId, "%s", imdb); vistoMarcado = visto; vistoChamadas++;
  return 1;
}
void vistoep_definir(const char *imdb, int t, int e, int visto) {
  (void)imdb; (void)t; (void)e; (void)visto; }
// Pendentes do menu que dependem de player/detalhe/folha: nao exercitados aqui.
int  detail_indice(void) { return -1; }
int  player_indice(void) { return -1; }
void player_do_inicio(void) {}
int  stream_folha_aberta(void) { return 0; }
int  stream_lista_do_alvo(const char *id) { (void)id; return 0; }
int  stream_n(void) { return 0; }
void stream_folha_contexto(const char *t) { (void)t; }
void stream_folha_nome(const char *n) { (void)n; }
void stream_folha_canal(int s) { (void)s; }
void stream_folha_item(int i) { (void)i; }
void stream_folha_abrir(void) {}
void stream_preferir(int i) { (void)i; }

static Uint32 relogio = 1000;
static void quadro(void) { relogio += 16; home_atualizar(0.016f, relogio); }

static const Fileira *naHome(const char *chave) {
  for (int r = 0; r < nFileiras; r++)
    if (!strcmp(fileiras[r].chave, chave)) return &fileiras[r];
  return NULL;
}
static const char *card(const Fileira *f, int c) {
  const CatItem *it = cat_item(fileiraItemIndice(f, c));
  return it ? it->imdb : "";
}
static void focar(const char *chave, int coluna) {
  const Fileira *f = naHome(chave);
  assert(f);
  for (int r = 0; r < nFileiras; r++)
    if (!strcmp(fileiras[r].chave, chave)) {
      focoHero = 0;
      foco.fileira = r;
      foco.coluna = coluna;
      if (r < FOCUS_MAX_FILEIRAS) foco.colunaLembrada[r] = coluna;
      return;
    }
}
static int temAcao(int acao) {
  for (int i = 0; i < cwMenuN; i++) if (cwMenuOps[i].acao == acao) return 1;
  return 0;
}
static int indiceAcao(int acao) {
  for (int i = 0; i < cwMenuN; i++) if (cwMenuOps[i].acao == acao) return i;
  return -1;
}
extern int ctx_abrir_cartaz_home_chamadas;
static void encerrarMenu(void) { if (cwMenuAberto) cwMenuFechar(1); }
static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  assert(cwMenuTecla(&e) == 1);
}

int main(void) {
  static CatItem it[5];
  static CatFileira fs[3];
  const Fileira *cw, *up, *lista;
  const char *futuros[1] = { "tt3" };
  const char *conta[1] = { "tt2" };
  int i;

  {
    // LOCAL, sem blob: as duas escolhas que o menu le sao deste aparelho
    // (somenteDesteAparelho em ajustes.c) e o blob da conta as ignora de
    // proposito. O arquivo e a porta que a TV usa.
    const char *dirDados = getenv("NUVIO_DADOS");
    assert(dirDados && dirDados[0]);
    dados_iniciar(dirDados);
    ajustes_dir(dirDados);
  }
  for (i = 0; i < 5; i++) {
    snprintf(it[i].imdb, sizeof it[i].imdb, "tt%d", i);
    snprintf(it[i].titulo, sizeof it[i].titulo, "T%d", i);
    snprintf(it[i].tipo, sizeof it[i].tipo, i == 0 ? "movie" : "series");
  }
  it[0].progresso = 40;                         // pausado (filme)
  it[1].progresso = 30; it[1].temporada = 2; it[1].episodio = 5;  // pausado (serie)
  it[2].progresso = 0; it[2].temporada = 3; it[2].episodio = 1;   // a seguir, exibido
  it[3].progresso = 0; it[3].temporada = 1; it[3].episodio = 2;   // a seguir, futuro
  it[4].progresso = 0;                                            // fileira comum
  it[0].imdb[2] = '0'; it[1].imdb[2] = '1'; it[2].imdb[2] = '2'; it[3].imdb[2] = '3';
  snprintf(fs[0].chave, sizeof fs[0].chave, "continue_watching");
  snprintf(fs[0].titulo, sizeof fs[0].titulo, "Continuar assistindo");
  fs[0].ini = 0; fs[0].n = 2;
  snprintf(fs[1].chave, sizeof fs[1].chave, "upcoming_section");
  snprintf(fs[1].titulo, sizeof fs[1].titulo, "Pr\xc3\xb3ximos epis\xc3\xb3""dios");
  fs[1].ini = 2; fs[1].n = 2;
  snprintf(fs[2].chave, sizeof fs[2].chave, "lista");
  snprintf(fs[2].titulo, sizeof fs[2].titulo, "Lista");
  fs[2].ini = 4; fs[2].n = 1;
  cat_definir_tudo(it, 5, fs, 3);
  cwo_conta_definir(conta, 1);          // tt2 = "a seguir" exibido
  cwo_publicar_futuros(futuros, 1);     // tt3 = "a seguir" ainda nao exibido
  quadro(); quadro();
  cw = naHome("continue_watching");
  up = naHome("upcoming_section");
  lista = naHome("lista");
  assert(cw && cw->n == 2 && up && up->n == 2 && lista && lista->n == 1);

  // 1. CARTAO PAUSADO: as cinco acoes, na ordem do Methods-06.
  focar("continue_watching", 0);
  abrirMenuCartaz();
  assert(cwMenuAberto && cwMenuN == 5);
  assert(cwMenuOps[0].acao == CW_OP_DETALHES);
  assert(cwMenuOps[1].acao == CW_OP_MANUAL);
  assert(cwMenuOps[2].acao == CW_OP_INICIO);
  assert(cwMenuOps[3].acao == CW_OP_ASSISTIDO);
  assert(cwMenuOps[4].acao == CW_OP_REMOVER);
  for (i = 0; i < cwMenuN; i++)
    assert(cwMenuOps[i].rot && cwMenuOps[i].rot[0]);
  assert(!strcmp(cwMenuOps[0].rot,
                 ajustes_idioma() == IDIOMA_EN ? "Go to details" : "Ver detalhes"));
  assert(cwMenuFoco == 0 && cwMenuNextUp == 0);

  // 2. O menu guarda a IDENTIDADE do cartao (serie pausada: T2E5).
  focar("continue_watching", 1);
  abrirMenuCartaz();
  assert(cwMenuAberto && cwMenuT == 2 && cwMenuE == 5);
  assert(temAcao(CW_OP_INICIO) && temAcao(CW_OP_ASSISTIDO));
  assert(!strcmp(cwMenuImdb, "tt1"));

  // 3. "Reproduzir manualmente" some quando a folha ja abre sozinha no OK:
  // "Escolher a fonte ao reproduzir" ligado (0 = ligado) tira a linha.
  {
    char caminho[1024];
    FILE *f;
    encerrarMenu();
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    f = fopen(caminho, "w");
    assert(f);
    fputs("continueWatchingEnabled 0\nescolherFonteManual 0\n", f);
    fclose(f);
    ajustes_dir(getenv("NUVIO_DADOS"));
  }
  assert(ajustes_fonte_manual() == 1);
  focar("continue_watching", 0);
  abrirMenuCartaz();
  assert(cwMenuAberto && !temAcao(CW_OP_MANUAL) && cwMenuN == 4);
  {
    char caminho[1024];
    FILE *f;
    cwMenuFechar(1);
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    f = fopen(caminho, "w");
    assert(f);
    fputs("continueWatchingEnabled 0\nescolherFonteManual 1\n", f);
    fclose(f);
    ajustes_dir(getenv("NUVIO_DADOS"));
  }
  assert(ajustes_fonte_manual() == 0);

  // 4. "A SEGUIR" EXIBIDO: sem comecar do inicio, com marcar como assistido.
  focar("upcoming_section", 0);
  abrirMenuCartaz();
  assert(cwMenuAberto && cwMenuNextUp == 1);
  assert(!temAcao(CW_OP_INICIO));
  assert(temAcao(CW_OP_ASSISTIDO));
  cwMenuFechar(1);

  // 5. "A SEGUIR" FUTURO: nem comecar do inicio nem marcar como assistido.
  focar("upcoming_section", 1);
  abrirMenuCartaz();
  assert(cwMenuAberto && cwMenuNextUp == 1);
  assert(!temAcao(CW_OP_INICIO) && !temAcao(CW_OP_ASSISTIDO));
  assert(temAcao(CW_OP_REMOVER));

  // 6. VOLTAR: foco volta ao MESMO cartao e o menu fecha.
  tecla(SDLK_ESCAPE);
  assert(!cwMenuAberto);
  assert(!focoHero && !strcmp(fileiras[foco.fileira].chave, "upcoming_section") &&
         foco.coluna == 1);

  // 7. COMECAR DO INICIO: pede o toque e arma a trava de retomada.
  focar("continue_watching", 0);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_INICIO);
  cwMenuAtivar();
  assert(!cwMenuAberto && home_pediu_tocar() == 1);
  assert(cwPendInicio == 1 && !strcmp(cwPendInicioImdb, "tt0"));
  cwPendInicio = 0;

  // 8. DETALHES: o mesmo pedido do toque no cartaz.
  focar("upcoming_section", 0);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_DETALHES);
  cwMenuAtivar();
  assert(!cwMenuAberto && home_pediu_abrir() == 1);

  // 9. REPRODUCAO MANUAL: pagina + expectativa da folha (nada de falso toque).
  focar("continue_watching", 0);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_MANUAL);
  cwMenuAtivar();
  assert(!cwMenuAberto && cwPendManual == 1);
  assert(!home_pediu_tocar() && home_pediu_abrir() == 1);
  cwPendManual = 0;

  // 10. REMOVER num cartao pausado: o card sai e o foco fica dentro da janela
  // nova, na mesma fileira.
  focar("continue_watching", 1);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_REMOVER);
  cwMenuAtivar();
  assert(!cwMenuAberto);
  quadro();
  cw = naHome("continue_watching");
  assert(cw && cw->n == 1 && !strcmp(card(cw, 0), "tt0"));
  assert(!focoHero && !strcmp(fileiras[foco.fileira].chave, "continue_watching"));
  assert(foco.coluna >= 0 && foco.coluna < cw->n);
  assert(naHome("upcoming_section") && naHome("upcoming_section")->n == 2);
  assert(naHome("lista") && naHome("lista")->n == 1);

  // 11. MARCAR COMO ASSISTIDO: historico gravado, retomada apagada, card fora.
  vistoChamadas = 0;
  focar("continue_watching", 0);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_ASSISTIDO);
  cwMenuAtivar();
  assert(vistoChamadas == 1 && !strcmp(vistoId, "tt0") && vistoMarcado == 1);
  assert(prog_removido_vence("tt0", 0) == 1);
  quadro();
  cw = naHome("continue_watching");
  assert(!cw || cw->n == 0);
  assert(naHome("upcoming_section") && naHome("upcoming_section")->n == 2);

  // 12. REMOVER "A SEGUIR" futuro: fica oculto em disco para a refacao nao
  // readmitir, e sai da fileira agora.
  focar("upcoming_section", 1);
  abrirMenuCartaz();
  cwMenuFoco = indiceAcao(CW_OP_REMOVER);
  cwMenuAtivar();
  quadro();
  assert(prog_oculto_vence("tt3", 0) == 1);
  up = naHome("upcoming_section");
  assert(up && up->n == 1 && !strcmp(card(up, 0), "tt2"));
  assert(naHome("lista") && naHome("lista")->n == 1);

  // 13. O MENU DO CATALOGO NAO MUDA: fileira comum continua no menu do cartaz
  // (ctx_abrir_cartaz_home no build Nuvio), nunca no menu de Continuar.
  ctx_abrir_cartaz_home_chamadas = 0;
  ctxFileiraChave[0] = 0;
  focar("lista", 0);
  abrirMenuCartaz();
  assert(!cwMenuAberto);
  assert(ctx_abrir_cartaz_home_chamadas == 1 && !strcmp(ctxFileiraChave, "lista"));

  puts("cwhome: ok");
  return 0;
}
