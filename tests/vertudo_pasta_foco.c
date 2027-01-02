// FOCO E ROlagem DA PASTA DE COLECAO (vertudo.c, exibicao Grade), sem janela
// e sem rede — o par T215/T218/T219/T220/T221 (folderDetail* do js de
// referencia). O que este teste cobra do aparelho:
//   1. (T218) entrada nova pela frente zera foco, rolagem, aba e celulas —
//      nao existe caminho que rehidrate um estado velho de outra sessao;
//   2. (T220) os titulos ja carregados estao todos na grade ANTES de qualquer
//      pedido de pagina; a pagina seguinte so sai quando o cursor chega perto
//      do fim, e os titulos continuam na tela enquanto a pagina vem;
//   3. (T221) a primeira linha assenta a grade no topo (scroll 0) e as linhas
//      de baixo guardam a margem nos dois sentidos (folga do recorte do
//      cabecalho em cima, teto de scroll embaixo);
//   4. (T215/T219) dados chegando nao mexem no foco nem na camera: o cartaz
//      focado segue a CHAVE (mesmo mudando de indice), e so a grade cresce;
//      sumiu o cartaz, o foco continua num indice valido (o vizinho que
//      tomou o lugar — comportamento da grade deterministica do aparelho).
//
// Inclui src/vertudo.c (o estado e estatico) e troca a lista da descoberta
// por uma semeada aqui, como tests/colecao_exibicao.c faz.
#include "gfx.h"
#include "nvtmp.h"
#include "tex_cache.h"
#include "text.h"
#include "catalogo.h"
#include "descoberta.h"
TxtLinha shot_text(TxtEstilo style, const char *s, int r, int g, int b, int a, float width);
void shot_background(int mode, GfxRect area, float radius, const char *url, float a);
int shot_hide_watched(void);
int shot_watched(const CatItem *it);
int shot_loading(void);
int shot_end(void);
int shot_error(void);
void shot_more(void);
void shot_filter_from(const char *base, const char *type, const char *id,
                      const char *genre, int page);
void shot_provider_from(const ColSource *s, int page);
unsigned shot_revisao(void);
const char *shot_tmdb_key(void);
const char *shot_trakt_client(void);
int shot_page(void);
int shot_collection(const ColSource *source, const char *base, NvPerfilSessao epoch,
                    CatItem *out, int limit, DescColecaoResultado *result);
int shot_vt_n(void);
int shot_vt_item(int i, CatItem *dst);
static GLuint fluxo_tex(const char *p, float w) { (void)p; (void)w; return 0; }
static void fluxo_cor(GfxRect r, float raio, float cr, float cg, float cb, float ca) {
  (void)r; (void)raio; (void)cr; (void)cg; (void)cb; (void)ca;
}
static void fluxo_rect(GfxRect r, GLuint t, GfxModo m, float f, float x, float y,
                       float raio, float cr, float cg, float cb, float ca) {
  (void)r; (void)t; (void)m; (void)f; (void)x; (void)y; (void)raio;
  (void)cr; (void)cg; (void)cb; (void)ca;
}
static void fluxo_recorte(float x, float y, float w, float h) { (void)x; (void)y; (void)w; (void)h; }
static void fluxo_sem_recorte(void) {}
static void fluxo_anel(GfxRect r, float raio, float esp, float cr, float cg, float cb, float ca) {
  (void)r; (void)raio; (void)esp; (void)cr; (void)cg; (void)cb; (void)ca;
}
#define tex_obter_larg fluxo_tex
#define gfx_cor fluxo_cor
#define gfx_rect fluxo_rect
#define gfx_recorte fluxo_recorte
#define gfx_sem_recorte fluxo_sem_recorte
#define gfx_anel fluxo_anel
#define ajustes_ocultar_filmes_vistos shot_hide_watched
#define desc_filme_visto shot_watched
#define desc_vertudo_carregando shot_loading
#define desc_vertudo_fim shot_end
#define desc_vertudo_erro shot_error
#define desc_vertudo_mais shot_more
#define desc_vertudo_filtro_desde shot_filter_from
#define desc_vertudo_fonte_desde shot_provider_from
#define desc_vertudo_revisao shot_revisao
#define desc_chave_tmdb shot_tmdb_key
#define nuvem_trakt_cliente shot_trakt_client
#define desc_vertudo_pagina shot_page
#define desc_colecao_inicial shot_collection
#define fundo_desenhar_modo shot_background
#define txt_linha_corta shot_text
#define desc_vertudo_n shot_vt_n
#define desc_vertudo_item shot_vt_item
#define desc_vertudo_n_bruto shot_vt_n
#define desc_vertudo_item_bruto shot_vt_item
#include "../src/vertudo.c"
#undef desc_colecao_inicial
#undef desc_vertudo_n
#undef desc_vertudo_item
#undef desc_vertudo_n_bruto
#undef desc_vertudo_item_bruto
#include <assert.h>

static int hideWatched, moreCalls, exhausted = 1, loading;
int shot_hide_watched(void) { return hideWatched; }
int shot_watched(const CatItem *it) { (void)it; return 0; }
int shot_loading(void) { return loading; }
int shot_end(void) { return exhausted; }
int shot_error(void) { return 0; }
void shot_more(void) { moreCalls++; loading = 1; }
static int openedSources;
static char openedBase[NV_ADDON_URL_MAX], openedType[8], openedId[96], openedGenre[96];
static unsigned shotRev;
unsigned shot_revisao(void) { return shotRev; }
int shot_page(void) { return 300; }
void shot_filter_from(const char *base, const char *type, const char *id,
                      const char *genre, int page) {
  (void)page;
  snprintf(openedBase, sizeof openedBase, "%s", base);
  snprintf(openedType, sizeof openedType, "%s", type);
  snprintf(openedId, sizeof openedId, "%s", id);
  snprintf(openedGenre, sizeof openedGenre, "%s", genre);
  openedSources++; loading = 1;
}
void shot_provider_from(const ColSource *s, int page) { (void)s; (void)page; assert(!"sem provedor aqui"); }
const char *shot_tmdb_key(void) { return "pasta-test-key"; }
const char *shot_trakt_client(void) { return "pasta-test-client"; }
int shot_collection(const ColSource *source, const char *base, NvPerfilSessao epoch,
                    CatItem *out, int limit, DescColecaoResultado *result) {
  (void)source; (void)base; (void)epoch; (void)out; (void)limit; (void)result;
  assert(!"a Vitrine nao abre neste teste");
  return 0;
}
#undef txt_linha_corta
TxtLinha shot_text(TxtEstilo style, const char *s, int r, int g, int b, int a, float width) {
  return txt_linha_corta(style, s, r, g, b, a, width);
}
void shot_background(int mode, GfxRect area, float radius, const char *url, float a) {
  (void)mode; (void)area; (void)radius; (void)url; (void)a;
}

// ------------------------------------------------------------------ a semente
static CatItem semente[400];
static int nSemente;
int shot_vt_n(void) { return nSemente; }
int shot_vt_item(int i, CatItem *dst) {
  if (i < 0 || i >= nSemente) return 0;
  if (dst) *dst = semente[i];
  return 1;
}
static void semear(int n) {
  nSemente = n;
  for (int i = 0; i < n; i++) {
    CatItem *c = &semente[i];
    memset(c, 0, sizeof *c);
    snprintf(c->imdb, sizeof c->imdb, "tt90%05d", i);
    snprintf(c->tipo, sizeof c->tipo, "movie");
    snprintf(c->titulo, sizeof c->titulo, "Pasta %d", i);
  }
}
static ColFolder pasta;
static ColSource fonte;
static void pastaPreencher(void) {
  memset(&pasta, 0, sizeof pasta);
  memset(&fonte, 0, sizeof fonte);
  snprintf(pasta.id, sizeof pasta.id, "pastafoco");
  snprintf(pasta.groupId, sizeof pasta.groupId, "franquias");
  snprintf(pasta.title, sizeof pasta.title, "Pasta de Foco");
  pasta.sources = &fonte; pasta.nSources = 1;
  snprintf(fonte.title, sizeof fonte.title, "Popular");
  snprintf(fonte.base, sizeof fonte.base, "https://pasta.invalid/base");
  snprintf(fonte.addonId, sizeof fonte.addonId, "addon0");
  snprintf(fonte.type, sizeof fonte.type, "movie");
  snprintf(fonte.catId, sizeof fonte.catId, "source0");
}
static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  vertudo_evento(&e);
}
// Mola da rolagem em repouso: nada muda por 30 quadros seguidos (teto 600).
static void pump(int quadros) {
  Uint32 agora = 1000;
  for (int i = 0; i < quadros; i++) vertudo_atualizar(1.0f / 60.0f, agora += 16);
}
static void pumpRepouso(void) {
  Uint32 agora = 1000;
  float antes = scrollY + 1.0f;
  for (int i = 0; i < 600 && fabsf(scrollY - antes) > 0.05f; i++) {
    antes = scrollY;
    vertudo_atualizar(1.0f / 60.0f, agora += 16);
  }
}

int main(void) {
  char dir[600];
  float scrollAntes;
  CatItem focado;
  snprintf(dir, sizeof dir, "%s/nv-vtpasta.XXXXXX", nvt_dir());
  assert(mkdtemp(dir));
  setenv("NUVIO_DADOS", dir, 1);
  dados_iniciar("deploy/app/art");
  semear(60);
  pastaPreencher();

  // 1. (T218) ENTRADA NOVA: a sessao comeca zerada, com a escolha gravada
  //    (aqui nenhuma) resolvendo para a Grade da 2.0.3, e a primeira fonte
  //    com endereco. Nao ha estado velho de outra sessao.
  vertudo_colecao(&pasta);
  assert(aberta && lay == VT_LAY_GRADE);
  assert(source == 0 && tabCursor == 0 && tabFocus == 0);
  assert(foco == 0 && scrollY == 0.0f && velY == 0.0f);
  assert(pedAbrir == -1 && celLay == -1 && orderN == -1);
  loading = 0;
  assert(openedSources == 1 && !strcmp(openedBase, "https://pasta.invalid/base"));

  // 2. (T220) TITULOS JA CARREGADOS ENTRAM ANTES DE QUALQUER PAGINA: os 60
  //    viram celulas na primeira passagem, e o cursor no topo nao pede nada.
  pump(120);
  assert(celN == 60 && foco == 0);
  assert(moreCalls == 0 && loading == 0);

  // 3. (T221) LINHAS DE BAIXO GUARDAM A MARGEM: o topo do cartaz focado nao
  //    entra por baixo do recorte do cabecalho (folga do zoom + anel), e o
  //    fundo obedece ao teto com os 120 px de folga.
  foco = 47;
  pumpRepouso();
  assert(scrollY > 0.0f);
  assert(VT_TOPO + celY[47] - scrollY >= VT_TOPO - 12.0f - 1.0f);
  scrollAntes = scrollY;
  { float maxY = VT_TOPO + celFim + VT_GAP_Y - (float)NV_TELA_H + 120.0f;
    if (maxY < 0.0f) maxY = 0.0f;
    foco = nSemente - 1;
    pumpRepouso();
    assert(scrollY <= maxY + 1.0f); }

  // 4. (T221) A PRIMEIRA LINHA ASSENTA A GRADE NO TOPO: voltar ao item 0
  //    assenta o scroll em 0 (o teto da linha 0 e negativo, o alvo gruda em 0).
  foco = 0;
  pumpRepouso();
  assert(fabsf(scrollY) < 1.0f);   // a mola assenta no topo (0 ou gruda no alvo)

  // 5. (T215/T219) DADOS CHEGANDO NAO MEXEM NO FOCO NEM NA CAMERA: foco no 30,
  //    mais 20 titulos no fim da lista — mesmo indice, mesma chave, mesma
  //    camera (a geometria da Grade nao muda com crescimento no fim).
  foco = 30;
  pumpRepouso();
  scrollAntes = scrollY;
  assert(viewItem(foco, &focado));
  { char chave[64]; snprintf(chave, sizeof chave, "%s", focado.imdb);
    semear(80); shotRev++;
    pumpRepouso();
    assert(foco == 30 && celN == 80);
    assert(viewItem(foco, &focado) && !strcmp(focado.imdb, chave));
    assert(fabsf(scrollY - scrollAntes) < 1.0f); }

  // 6. (T215) O CARTAZ QUE MUDA DE LUGAR E SEGUIDO PELA CHAVE: tirar 5 titulos
  //    antes dele; o foco desce com o titulo (30 -> 25), nao fica no indice.
  { char chave[64];
    assert(viewItem(foco, &focado));
    snprintf(chave, sizeof chave, "%s", focado.imdb);
    memmove(semente + 25, semente + 30, sizeof(CatItem) * (size_t)(nSemente - 30));
    nSemente -= 5; shotRev++;
    pump(60);
    assert(foco == 25);
    assert(viewItem(foco, &focado) && !strcmp(focado.imdb, chave)); }

  // 7. (T219) O CARTAZ SUMIU: o foco continua num indice valido da grade (o
  //    vizinho que tomou o lugar) — nunca fora dos limites, nunca no titulo
  //    que saiu.
  { char chave[64];
    assert(viewItem(foco, &focado));
    snprintf(chave, sizeof chave, "%s", focado.imdb);
    memmove(semente + 25, semente + 26, sizeof(CatItem) * (size_t)(nSemente - 26));
    nSemente--; shotRev++;
    pump(60);
    assert(foco >= 0 && foco < celN);
    assert(viewItem(foco, &focado) && strcmp(focado.imdb, chave)); }

  // 8. (T220) A PAGINA SEGUINTE SO SAI PELO FIM: cursor andado por teclado
  //    (como o dono faz) ate a ultima linha pede UMA pagina; os titulos ja na
  //    grade continuam nela enquanto a pagina vem.
  exhausted = 0;
  { int i;
    for (i = 0; i < 200 && foco < celN - 1; i++) tecla(SDLK_DOWN);
    assert(foco == celN - 1);
    assert(moreCalls == 1 && loading);
    assert(celN == nSemente);   // os 74 continuam na grade
    pump(30);
    assert(celN == nSemente); }
  loading = 0; exhausted = 1;

  // 9. (T218) REENTRADA PELA FRENTE depois da sessao usada: foco, rolagem,
  //    aba e celulas zeram de novo — nada do titulo focado ou do scroll
  //    antigo vaza para a entrada nova.
  vertudo_colecao(&pasta);
  assert(aberta && lay == VT_LAY_GRADE);
  assert(source == 0 && tabCursor == 0 && tabFocus == 0);
  assert(foco == 0 && scrollY == 0.0f && velY == 0.0f);
  assert(pedAbrir == -1 && celLay == -1 && orderN == -1);

  puts("pasta de colecao (Grade): entrada nova, foco por chave na chegada de dados, snap/margem do scroll e pagina pelo fim PASS");
  return 0;
}
