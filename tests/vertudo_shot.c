// CAPTURA DAS ABAS DA PAGINA DE COLECAO, nos dois estados, sem rede.
//
// Pedido do dono (19/09/2026): "vamos melhorar essas abas que nao estao
// legais, deixar mais parecido com o restante do app". As abas eram pilulas
// de 304x58 com anel, sublinhado e escala no foco — tres sinais que o resto do
// app ja abandonou (NV_COR_FOCO em layout.h; abas do painel de Salvos). Esta
// captura prova a gramatica nova:
//
//   com o D-pad nas abas:  a aba do cursor preenchida na cor de realce com
//                          texto escuro, a aberta em superficie clara;
//   com o D-pad na grade:  so a aberta clara, as outras quase transparentes.
//
// Inclui src/vertudo.c: `collection`, `tabFocus`, `tabCursor` e `source` sao
// estaticos, e semear por dentro e o unico jeito de fotografar sem addon.
// #359: a grade com titulos, sem rede. vertudo.c le os itens por
// desc_vertudo_n/desc_vertudo_item; com SHOT_GRADE>0 eles vem daqui.
static int shotGrade;
#define desc_vertudo_n shot_vertudo_n
#define desc_vertudo_item shot_vertudo_item
#define desc_colecao_inicial shot_colecao_inicial
#include "../src/vertudo.c"
#include "nvtmp.h"
#include "experiencia.h"
#undef desc_vertudo_n
#undef desc_vertudo_item
#undef desc_colecao_inicial
int desc_vertudo_n(void);
int desc_vertudo_item(int i, CatItem *dst);
int shot_vertudo_n(void) { return shotGrade ? shotGrade : desc_vertudo_n(); }
int shot_vertudo_item(int i, CatItem *dst) {
  if (!shotGrade) return desc_vertudo_item(i, dst);
  if (i < 0 || i >= shotGrade || !dst) return 0;
  memset(dst, 0, sizeof *dst);
  snprintf(dst->imdb, sizeof dst->imdb, "tt%07d", 100 + i);
  snprintf(dst->tipo, sizeof dst->tipo, "movie");
  snprintf(dst->titulo, sizeof dst->titulo, "Titulo %d", i + 1);
  snprintf(dst->genero, sizeof dst->genero, "Filme · Drama");
  snprintf(dst->meta, sizeof dst->meta, "%d · 120 min", 1992 + i * 3);
  snprintf(dst->sinopse, sizeof dst->sinopse, "Sinopse de exemplo para o painel da direita.");
  if (i == 1 || i == 5) dst->progresso = i == 1 ? 39 : 45;   // em andamento ("Parou em")
  snprintf(dst->poster, sizeof dst->poster, "deploy/app/art/%02d.jpg", i % 30);
  snprintf(dst->backdrop, sizeof dst->backdrop, "deploy/app/art/%02d.jpg", i % 30);
  return 1;
}
int shot_colecao_inicial(const ColSource *s, const char *base, NvPerfilSessao sessao,
                         CatItem *itens, int limite, DescColecaoResultado *resultado) {
  (void)base;
  int primeiro = !strcmp(s->catId, "premieres") ? 8 : 0;
  int n = 0;
  while (n < limite && shot_vertudo_item(primeiro + n, &itens[n])) n++;
  *resultado = (DescColecaoResultado){ .n = n };
  return nv_perfil_sessao_atual(sessao);
}
#include "rail_shot.h"
#include <SDL2/SDL_image.h>
#include <assert.h>

static ColFolder pasta;
static ColSource pastaFontes[COL_SOURCE_MAX];   // a pasta so aponta (#255)

static void captura(const char *nome, SDL_Window *win) {
  int i;
  const int quadros = shotGrade && getenv("NUVIO_FOLDER_SETTLED") ? 220 : 90;
  rail_shot_aplicar();
  for (i = 0; i < quadros; i++) {
    SDL_PumpEvents();
    txt_novo_quadro();
    tex_novo_quadro();
    tex_bombear(6);
    gfx_novo_quadro();
    glClearColor(0.051f, 0.051f, 0.051f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    vertudo_atualizar(1.0f / 60.0f, SDL_GetTicks());
    vertudo_desenhar(SDL_GetTicks());
    if (!getenv("NUVIO_FOLDER_MODE")) rail_shot_desenhar(MENU_INICIO);
    if (i == quadros - 1) {
      if (quadros > 90)
        for (int k = 0; k < shotGrade; k++) {
          CatItem item;
          assert(shot_vertudo_item(k, &item));
          assert(tex_aspecto(item.poster) > 0.0f);
        }
      if (getenv("NUVIO_FOLDER_MODE") && folderFileiras() > 0)
        assert(tex_aspecto(col_banner(collection)) > 0.0f);
      unsigned char *pix = malloc(1920 * 1080 * 4);
      SDL_Surface *s;
      int y;
      assert(pix);
      glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
      s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
      assert(s);
      for (y = 0; y < 1080; y++)
        memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
      assert((strstr(nome,".png") ? IMG_SavePNG(s,nome) : SDL_SaveBMP(s,nome)) == 0);
      SDL_FreeSurface(s);
      free(pix);
    }
    SDL_GL_SwapWindow(win);
    if (quadros > 90) SDL_Delay(8);
  }
  printf("captura: %s\n", nome);
}

// O quadro atual da janela, em PNG (a captura de 3 quadros do foco usa).
static void salvarQuadro(const char *nome) {
  unsigned char *pix = malloc(1920 * 1080 * 4);
  SDL_Surface *s;
  int y;
  assert(pix);
  glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
  s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  assert(s);
  for (y = 0; y < 1080; y++)
    memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
  assert(IMG_SavePNG(s, nome) == 0);
  SDL_FreeSurface(s);
  free(pix);
  printf("captura: %s\n", nome);
}

static void fonte(int i, const char *titulo, const char *tipo) {
  ColSource *s = &pasta.sources[i];
  snprintf(s->title, sizeof s->title, "%s", titulo);
  snprintf(s->type, sizeof s->type, "%s", tipo);
  snprintf(s->base, sizeof s->base, "https://exemplo.invalid/%d", i);
  snprintf(s->catId, sizeof s->catId, "cat%d", i);
}

int main(int argc, char **argv) {
  const char *saida = argc > 1 ? argv[1] : nvt("/nuvio-vertudo");
  char nome[600];
  SDL_Window *w;
  pasta.sources = pastaFontes;
  SDL_GLContext gl;

  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  // GLES2 dialect like the TV; desktop 2.1 compat segfaults llvmpipe here
  // (same note as busca_shot.c / retry_shot.c).
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
#endif
  w = SDL_CreateWindow("Nuvio: abas da colecao", SDL_WINDOWPOS_CENTERED,
                       SDL_WINDOWPOS_CENTERED, 1920, 1080,
                       SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  assert(w);
  gl = SDL_GL_CreateContext(w);
  assert(gl);
  SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, 1920, 1080);
  gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  ajustes_iniciar();
  assert(txt_iniciar("deploy/app", 1));
  tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");

  snprintf(pasta.title, sizeof pasta.title, "Netflix");
  snprintf(pasta.group, sizeof pasta.group, "Streaming");
  fonte(0, "Netflix", "movie");
  fonte(1, "Netflix", "series");
  fonte(2, "Netflix Top 10", "movie");
  fonte(3, "Netflix Top 10", "series");
  fonte(4, "Netflix Kids Top 10", "movie");
  fonte(5, "Netflix Kids Top 10", "series");
  fonte(6, "Latest Netflix", "movie");
  pasta.nSources = 7;
  collection = &pasta;
  snprintf(titulo, sizeof titulo, "%s", pasta.title);
  aberta = 1; anim = 1.0f; source = 0;

  // Catalog See All (passo 19): a mesma grade de 12 itens do folder_reference,
  // aberta como catalogSeeAll (sem pasta, sem painel, sem rail) para o diff
  // 1080p contra tests/seeall_reference.html.
  if (getenv("NUVIO_SEEALL")) {
    char config[600];
    dados_iniciar("deploy/app/art");
    snprintf(config, sizeof config, "%s/ajustes.txt", dados_dir());
    FILE *f = fopen(config, "w"); assert(f);
    fputs("idioma 1\nselected_theme 0\nposterLabelsEnabled 1\n"
          "catalogTypeSuffixEnabled 1\n", f);
    fclose(f); ajustes_dir(dados_dir());
    if (!getenv("NUVIO_SEEALL_NOLABELS")) {
      // V_LIGA: valor 0 = ligado (a chave do ajustes.txt e posterLabelsEnabled).
      assert(ajustes_shot_valor("posterLabelsEnabled", 0));
      assert(ajustes_rotulos_poster());
    }
    shotGrade = 12;
    catalogoSeeAll = 1;
    collection = NULL;
    snprintf(titulo, sizeof titulo, "Movies");
    aberta = 1; anim = 1.0f; source = tabCursor = tabFocus = 0; foco = 0;
    layEscolha = VT_LAY_GRADE; lay = VT_LAY_GRADE; semVitrineAuto = 1;
    scrollY = 0.0f;
    setenv("NUVIO_FOLDER_MODE", "seeall", 1);   // sem rail na captura oficial
    setenv("NUVIO_FOLDER_SETTLED", "1", 1);
    assert(seeAllNuvio());
    snprintf(nome, sizeof nome, "%s-seeall.png", saida); captura(nome, w);
    { SDL_Event e = {.type = SDL_KEYDOWN}; e.key.keysym.sym = SDLK_ESCAPE;
      vertudo_evento(&e); assert(!aberta); }
    goto fim;
  }

  const char *modo = getenv("NUVIO_FOLDER_MODE");
  if (modo) {
    char config[600], json[1200];
    dados_iniciar("deploy/app/art");
    snprintf(config, sizeof config, "%s/ajustes.txt", dados_dir());
    FILE *f = fopen(config, "w"); assert(f);
    // Settings use the original native option indices (first option is On).
    fputs("idioma 1\nselected_theme 0\nposterLabelsEnabled 1\ncatalogTypeSuffixEnabled 1\n"
          "modernLandscapePostersEnabled 1\nmodernHeroFullScreenBackdropEnabled 1\n", f);
    fclose(f); ajustes_dir(dados_dir());
    int abasLocais = !strcmp(modo, "saved-tabs");
    int modern = abasLocais || !strcmp(modo, "modern");
    const char *persistido = abasLocais ? "ROWS" : modern ? "TABBED_GRID" : modo;
    snprintf(json, sizeof json,
             "{\"collections\":[{\"id\":\"streaming\",\"title\":\"Streaming\",\"viewMode\":\"%s\","
             "\"folders\":[{\"id\":\"netflix\",\"title\":\"Netflix\","
             "\"heroBackdropUrl\":\"deploy/app/art/22.jpg\",\"sources\":["
             "{\"title\":\"Oscar\",\"addonBaseUrl\":\"https://example.invalid\",\"type\":\"movie\",\"catalogId\":\"oscar\"},"
             "{\"title\":\"Premieres\",\"addonBaseUrl\":\"https://example.invalid\",\"type\":\"series\",\"catalogId\":\"premieres\"}"
             "]}]}]}", persistido);
    assert(col_definir_json(json) == 1);
#ifdef NV_TPK_NUVIO_HOME
    if (abasLocais)
      assert(col_local_disp_definir("streaming", "", 1, COL_VIEW_TABBED_GRID, 1));
    experiencia_perfil_carregar(1);
    assert(experiencia_layout_definir_settings(modern ? EXP_ESCOLHA_MODERNO : EXP_ESCOLHA_CLASSICO));
#endif
    shotGrade = 12;
    CatItem inicial;
    assert(shot_vertudo_item(0, &inicial));
    cat_definir(&inicial, 1);
    vertudo_colecao(col_folder(0));
#ifdef NV_TPK_NUVIO_HOME
    int esperado = abasLocais ? COL_VIEW_TABBED_GRID :
                   modern || !strcmp(modo, "FOLLOW_LAYOUT") ? COL_VIEW_FOLLOW_LAYOUT :
                   !strcmp(modo, "ROWS") ? COL_VIEW_ROWS : COL_VIEW_TABBED_GRID;
    assert(folderModo == esperado);
    if (esperado != COL_VIEW_TABBED_GRID) {
      assert(lay == VT_LAY_VITRINE && vitMulti && vitN == 2 && !tabFocus);
      Uint32 fimCarga = SDL_GetTicks() + 2500u;
      while (vitLin[0].n != 12 || vitLin[1].n != 4) {
        assert((Sint32)(fimCarga - SDL_GetTicks()) > 0);
        vertudo_atualizar(1.0f / 60.0f, SDL_GetTicks());
        SDL_Delay(4);
      }
      assert(vitItem(0, 0) && vitItem(1, 0) && !strcmp(vitItem(1, 0)->titulo, "Titulo 9"));
      assert(!vitTemVerTudo(0) && !vitTemVerTudo(1));
    } else assert(lay == VT_LAY_GRADE && folderNuvio());
#else
    assert(lay == VT_LAY_GRADE && !folderFileiras() && tabFocus);
#endif
    snprintf(nome, sizeof nome, "%s-%s.png", saida, modo); captura(nome, w);
#ifdef NV_TPK_NUVIO_HOME
    if (folderFileiras() > 0) {
      SDL_Event e = {.type = SDL_KEYDOWN};
      e.key.keysym.sym = SDLK_UP; vertudo_evento(&e); assert(!tabFocus);
      e.key.keysym.sym = SDLK_RIGHT; vertudo_evento(&e); assert(vitFC == 1);
      e.key.keysym.sym = SDLK_DOWN; vertudo_evento(&e); assert(vitFR == 1 && vitFC == 0);
      e.key.keysym.sym = SDLK_UP; vertudo_evento(&e); assert(vitFR == 0 && vitFC == 1);
      e.key.keysym.sym = SDLK_RETURN; vertudo_evento(&e); assert(vertudo_pediu_abrir() >= 0);
    }
#endif
    { SDL_Event e = {.type = SDL_KEYDOWN}; e.key.keysym.sym = SDLK_ESCAPE;
      vertudo_evento(&e); assert(!aberta); }
    goto fim;
  }

  if (getenv("NUVIO_SHOT_ABASTOPO")) {
    static const int idiomas[] = {IDIOMA_PT, IDIOMA_DE, IDIOMA_RU};
    static const char *cod[] = {"pt", "de", "ru"};
    for (int k = 0; k < 3; k++) {
      char config[600];
      snprintf(config,sizeof config,"%s/ajustes.txt",getenv("NUVIO_DADOS"));
      FILE *f=fopen(config,"w"); assert(f);
      fprintf(f,"idioma %d\n",idiomas[k]); fclose(f);
      ajustes_dir(getenv("NUVIO_DADOS"));
      ajustes_definir_abas_estilo(VT_AB_TOPO);
      assert(estiloAbas()==VT_AB_TOPO);
      shotGrade=12; tabFocus=0; tabCursor=0; foco=0;
      snprintf(nome,sizeof nome,"%s-%s-menu.png",saida,cod[k]); captura(nome,w);
      tabFocus=1; tabCursor=cabN()+1;
      snprintf(nome,sizeof nome,"%s-%s-icone.png",saida,cod[k]); captura(nome,w);
      SDL_Event e={0}; e.type=SDL_KEYDOWN; e.key.keysym.sym=SDLK_RETURN;
      vertudo_evento(&e); assert(ajustes_abas_estilo()==VT_AB_CHIPS);
      for(int j=0;j<4;j++)vertudo_evento(&e);
      assert(estiloAbas()==VT_AB_TOPO && tabCursor==cabN()+1);
      e.key.keysym.sym=SDLK_LEFT; vertudo_evento(&e); assert(tabCursor==cabN());
      e.key.keysym.sym=SDLK_RIGHT; vertudo_evento(&e); assert(tabCursor==cabN()+1);
    }
    goto fim;
  }

  // AS ABAS DA PAGINA DE STREAMING (#205, Netflix na TCL): a fileira na ordem
  // do catalogo, a primeira aba colada no logo, a capsula do foco deslizando
  // e o degradê da marca sem o degrau duro no meio da tela.
  if (getenv("NUVIO_SHOT_STREAMTABS")) {
    memset(pastaFontes, 0, sizeof pastaFontes);
    memset(&pasta, 0, sizeof pasta);
    pasta.sources = pastaFontes;
    snprintf(pasta.title, sizeof pasta.title, "Netflix");
    snprintf(pasta.group, sizeof pasta.group, "Streaming");
    fonte(0, "Latest Netflix", "movie");
    fonte(1, "Latest Netflix", "series");
    fonte(2, "Top Rated Netflix", "movie");
    fonte(3, "Top Rated Netflix", "series");
    fonte(4, "Netflix Kids Top 10", "movie");
    fonte(5, "Netflix Kids Top 10", "series");
    fonte(6, "New on Netflix", "movie");
    fonte(7, "New on Netflix", "series");
    pasta.nSources = 8;
    collection = &pasta;
    snprintf(titulo, sizeof titulo, "%s", pasta.title);
    aberta = 1; anim = 1.0f; source = 0; shotGrade = 10;
    ajustes_definir_abas_estilo(VT_AB_CHIPS);
    // 1) REPOUSO: foco no conteudo, fileira encostada no logo, 1a aba visivel.
    tabFocus = 0; tabCursor = 0; foco = 0;
    snprintf(nome, sizeof nome, "%s-repouso.png", saida); captura(nome, w);
    // 2) TRES QUADROS DO FOCO: o cursor salta para a 4a aba e a capsula
    // desliza — partida, meio do caminho, assentada.
    tabFocus = 1; tabCursor = 0;
    { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RIGHT;
      int quadro = 0, i;
      for (i = 0; i < 3; i++) vertudo_evento(&e);
      assert(tabCursor == 3);
      rail_shot_aplicar();
      for (i = 0; i < 90; i++) {
        SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
        gfx_novo_quadro();
        glClearColor(0.051f, 0.051f, 0.051f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        vertudo_atualizar(1.0f / 60.0f, SDL_GetTicks());
        vertudo_desenhar(SDL_GetTicks());
        rail_shot_desenhar(MENU_INICIO);
        if (i == 0 || i == 6 || i == 25) {
          snprintf(nome, sizeof nome, "%s-foco-%d.png", saida, ++quadro);
          salvarQuadro(nome);
        }
        SDL_GL_SwapWindow(w);
      } }
    goto fim;
  }

  tabFocus = 1; tabCursor = 1;
  snprintf(nome, sizeof nome, "%s-abas-foco.bmp", saida);
  captura(nome, w);

  tabFocus = 0; tabCursor = 0;
  snprintf(nome, sizeof nome, "%s-abas-grade.bmp", saida);
  captura(nome, w);

  // Cursor no fim: a faixa rola para a ultima aba entrar inteira.
  tabFocus = 1; tabCursor = 6;
  snprintf(nome, sizeof nome, "%s-abas-fim.bmp", saida);
  captura(nome, w);

  // PASTA NETFLIX DA CONTA SEM TITULO NAS FONTES (01/10): colecoes.c copia o
  // catId para o titulo e o manifesto nao casou pela base — a aba mostrava
  // "streaming_netflix_movies · Movies". Agora: so o tipo.
  memset(pastaFontes, 0, sizeof pastaFontes);
  fonte(0, "streaming_netflix_movies", "movie");
  fonte(1, "streaming_netflix_series", "series");
  snprintf(pasta.sources[0].catId, sizeof pasta.sources[0].catId, "streaming_netflix_movies");
  snprintf(pasta.sources[1].catId, sizeof pasta.sources[1].catId, "streaming_netflix_series");
  pasta.nSources = 2;
  tabFocus = 1; tabCursor = 0;
  snprintf(nome, sizeof nome, "%s-abas-idcru.bmp", saida);
  captura(nome, w);

  // #359: grade com titulos e o painel da direita, foco na 1a coluna. Com a
  // rail fixa da Moderna a 5a coluna entrava por baixo do painel.
  memset(pastaFontes, 0, sizeof pastaFontes);
  fonte(0, "Oscar", "movie");
  fonte(1, "Oscar", "series");
  pasta.nSources = 2;
  shotGrade = 12; tabFocus = 0; tabCursor = 0; foco = 0;
  snprintf(nome, sizeof nome, "%s-grade-painel.bmp", saida);
  captura(nome, w);
#ifdef NV_TPK_NUVIO_HOME
  // folderDetail TABBED_GRID: pasta Grade comum entra no molde oficial
  // (topo da grade 233.48 com abas; 167.88 com uma fonte so).
  assert(folderNuvio());
  assert(fabsf(folderTopo() - 233.48f) < 0.01f);
  pasta.nSources = 1;
  assert(fabsf(folderTopo() - 167.88f) < 0.01f);
  pasta.nSources = 2;
#else
  assert(!folderNuvio());
#endif
  shotGrade = 0;

  // FILMOGRAFIA DE DIRETOR (205): retrato do pacote, retrato menor ("so TMDB",
  // sem rede aqui) e sem imagem. NV_SHOT_PACOTE aponta o PNG do pacote.
  { const char *pacote = getenv("NV_SHOT_PACOTE");
    const char *fotos[3] = { pacote ? pacote : "deploy/app/art/cinematic/portrait.png",
                             "deploy/app/art/03.jpg", NULL };
    const char *rot[3] = { "pacote", "tmdb", "semfoto" };
    int k;
    // Vistos conhecidos (historico unificado Nuvio/Trakt/Simkl): 1o, 3o e 4o.
    cat_historico_definir_id("tt0000100", "movie", 1);
    cat_historico_definir_id("tt0000102", "movie", 1);
    cat_historico_definir_id("tt0000103", "movie", 1);
    { // Datas de visto e uma parada no meio, como o progresso sincronizado traz.
      static const struct { const char *id; double pos; long long ms; } sem[] = {
        { "tt0000100", 7200, 1710201600000LL },   // 12 mar 2024
        { "tt0000102", 7000, 1738368000000LL },   // 1 fev 2025
        { "tt0000101", 2820, 1760000000000LL } }; // parou em 47 min
      int q;
      for (q = 0; q < 3; q++) {
        ProgRegistro r;
        memset(&r, 0, sizeof r);
        snprintf(r.contentId, sizeof r.contentId, "%s", sem[q].id);
        prog_chave(r.chave, sizeof r.chave, sem[q].id, 0, 0);
        snprintf(r.tipo, sizeof r.tipo, "movie");
        r.posSeg = sem[q].pos; r.durSeg = 7200; r.lastWatchedMs = sem[q].ms; r.tocou = 1;
        prog_aplicar_remoto(&r);
      }
    }
    for (k = 0; k < 3; k++) {
      char cmd[1400];
      memset(pastaFontes, 0, sizeof pastaFontes);
      memset(&pasta, 0, sizeof pasta);
      pasta.sources = pastaFontes;
      snprintf(pasta.title, sizeof pasta.title, "Quentin Tarantino");
      snprintf(pasta.group, sizeof pasta.group, "Directors");
      fonte(0, "Quentin Tarantino", "movie");
      pasta.nSources = 1;
      if (fotos[k]) {
        snprintf(pasta.frameDir, sizeof pasta.frameDir, "%s/dir%d", getenv("NUVIO_DADOS"), k);
        if (access(fotos[k], R_OK) == 0) {
          snprintf(cmd, sizeof cmd, "mkdir -p '%s' && cp '%s' '%s/portrait%s'", pasta.frameDir, fotos[k],
                   pasta.frameDir, strstr(fotos[k], ".png") ? ".png" : ".jpg");
        } else {
          // O retrato do pacote pode nao vir no checkout (arvore Linux):
          // sem o arquivo a cena roda como a variante sem foto, sem abortar.
          snprintf(cmd, sizeof cmd, "mkdir -p '%s'", pasta.frameDir);
        }
        assert(system(cmd) == 0);
      }
      snprintf(titulo, sizeof titulo, "%s", pasta.title);
      assert(!folderNuvio());   // diretor e filmografia, fora do folderDetail
      shotGrade = 8; tabFocus = 0; tabCursor = 0; foco = 0;
      snprintf(nome, sizeof nome, "%s-diretor-%s.bmp", saida, rot[k]);
      captura(nome, w);
      // Mesmo diretor em cada exibicao: o check unico e a barra de progresso.
      if (k == 0) {
        static const int lays[4] = { VT_LAY_GRADE, VT_LAY_LINHA, VT_LAY_RANKING, VT_LAY_SAGA };
        static const char *rl[4] = { "grade", "linha", "ranking", "saga" };
        int q;
        for (q = 0; q < 4; q++) {
          layEscolha = lays[q]; resolverLayout();
          snprintf(nome, sizeof nome, "%s-estilo-%s.bmp", saida, rl[q]);
          captura(nome, w);
        }
        layEscolha = VT_LAY_AUTO; resolverLayout();
      }
    }
    shotGrade = 0;
  }

fim:
  tex_encerrar();
  txt_encerrar();
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(w);
  SDL_Quit();
  return 0;
}
