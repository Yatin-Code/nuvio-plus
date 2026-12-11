// TELA "REORDER HOME CATALOGS" (checkpoint 14) — o equivalente nativo de
// js/ui/screens/plugin/catalogOrderScreen.js. Modulo proprio e fechado, no
// padrao da tela de setup (essencial.c): estado, copia official (os fallbacks
// em ingles do proprio arquivo official, regra CLONE-01), as teclas do
// onKeyDown oficial (catalogOrderScreen.js:346-398), a sessao de reordenacao
// (reorderSession.js) e a persistencia pela TABELA NATIVA das fileiras
// (fileiras.c — o store da ordem da home na TV).
//
// MAPA DO OFICIAL PARA O STORE NATIVO (cada porta, e o que nao tem porta):
//   HomeCatalogStore.order       -> a ordem da tabela fil_ (fil_mover).
//   HomeCatalogStore.disabled    -> o oculta da pessoa: Disable e
//                                   fil_remover (a porta que a folha de
//                                   Ajustes usa, "Removida da Home"); Enable e
//                                   fil_alternar, que RELIGA NO LUGAR — a
//                                   linha volta na posicao que ja tinha, que e
//                                   o que o oficial faz tirando a chave do
//                                   disabled e deixando o order mandar.
//   setOrder -> sync push        -> NAO EXISTE de proposito (a trava esta no
//                                   topo de catordem.h/fileiras.h: empurrar de
//                                   volta apaga a configuracao da pessoa nos
//                                   OUTROS aparelhos — {"localItems":54,
//                                   "remoteItems":43}). A mudanca e local,
//                                   como toda a tela de Ajustes; a reacao e a
//                                   mesma folha: proteger_ajustes +
//                                   desc_remontar_fileiras (fileirasReagir).
//   collection.pinToTop          -> NAO EXISTE no nativo (nenhum campo de pino
//                                   em colecoes.c/fileiras.c/catordem.c). As
//                                   linhas travadas do oficial ("Pinned to
//                                   top", o cadeado, o toast
//                                   catalog_order_pin_to_move_toast) ficam
//                                   implementadas e DORMENTES: trancada() e
//                                   sempre 0 enquanto o store nao tiver pino.
//                                   Lacuna registrada, nao aproximada.
//   customTitles                 -> NAO EXISTE no nativo; o h2 mostra o titulo
//                                   que o store ja tem (fil_titulo). Lacuna.
//   catalogs de media server     -> o nativo nao tem media server; as linhas
//                                   "nuvio-server://" do oficial nao existem
//                                   aqui (a linha "Continuar assistindo" do
//                                   nativo e LINHA DO APP, que a lista
//                                   oficial nao tem). Lacuna.
//   troca dentro da lista so     -> o oficial troca a linha em sessao com a
//                                   VIZINHA DA LISTA (catalogos + colecoes,
//                                   ocultas inclusive). O store nativo so tem
//                                   fil_mover, que troca com a proxima linha
//                                   LIGADA (pula ocultas, cruza linhas do
//                                   app). Entao: a reordenacao aqui corre
//                                   entre as LIGADAS, e a oculta NAO TEM col
//                                   0 (a mesma mecanica do oficial para as
//                                   linhas de pino: linha que nao se move
//                                   perde o controle de reordenar). Lacuna
//                                   registrada no comentario do modelo.
//
// MEDIDAS: components-28.css:369-449 (.catalog-order-*), components-29.css:1-48
// (as acoes e o foco) e components-66.css:60-110 (o modo de mover e o aviso),
// a 1920x1080 com as cores de base.css (--bg-color #0d0d0d, --card-bg #222222,
// --focus-bg #303030, --focus-color #fff, --text-secondary #b3b3b3).
#ifdef NV_TPK_NUVIO_HOME
#include "catalogos.h"
#include "experiencia.h"
#include "fileiras.h"
#include "colecoes.h"
#include "sync.h"
#include "descoberta.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include "ajustes.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

// --- COPIA OFFICIAL -----------------------------------------------------------
// catalogOrderScreen.js:287-298 e 255/277 (os fallbacks de t(); nenhuma destas
// chaves existe em idioma_tab.h — regra CLONE-01, como as da rota plugin).
#define CAT_TXT_TITULO   "Reorder Home Catalogs"
#define CAT_TXT_SUB      "This controls catalog row order on Home (Classic + Modern + Grid)."
#define CAT_TXT_VAZIO    "No home catalogs available yet."
#define CAT_TXT_AVISO    "Remove pin to top from collection to move"
#define CAT_TXT_DESLIGAR "Disable"
#define CAT_TXT_LIGAR    "Enable"
#define CAT_TXT_PRONTO   "Done"

// Duracao do showPinnedNotice (catalogOrderScreen.js:212-218): 3000 ms.
#define CAT_AVISO_MS     3000u

// --- CORES (base.css + components-28/29/66) ------------------------------------
#define CAT_FUNDO   0.051f   // #0d0d0d  --bg-color
#define CAT_CARTAO  0.133f   // #222222  --card-bg
#define CAT_FOCO    0.188f   // #303030  --focus-bg
#define CAT_SEC     0.702f   // #b3b3b3  --text-secondary
#define CAT_TER     0.302f   // #4d4d4d  is-disabled
#define CAT_MARCADO 0.200f   // #333333  --border-color

// --- MEDIDAS (px a 1920x1080) ---------------------------------------------------
#define CAT_PAD_X        96.0f    // .catalog-order-main padding 48px 96px 128px
#define CAT_PAD_TOPO     48.0f
#define CAT_PAD_BASE     128.0f
#define CAT_SUB_VAO      16.0f    // .catalog-order-subtitle margin 16px 0 0
#define CAT_LISTA_VAO    32.0f    // .catalog-order-list margin-top 32px
#define CAT_GAP          32.0f    // gap da lista
#define CAT_CARTAO_PAD   40.0f    // .catalog-order-card padding 40px
#define CAT_CARTAO_RAIO  24.0f    // border-radius 24px
#define CAT_H2_VAO       8.0f     // .catalog-order-card-subtitle margin 8px 0 0
#define CAT_ACOES_VAO    16.0f    // .catalog-order-card-actions gap 16px
#define CAT_ACAO_W       108.0f   // .catalog-order-action min-width
#define CAT_ACAO_H       88.0f    // min-height
#define CAT_ACAO_ICONE   44.0f    // .material-icons 44px
#define CAT_AVISO_BASE   48.0f    // .catalog-order-pinned-notice bottom 48px

// --- MODELO ---------------------------------------------------------------------
// O snapshot da montagem (collectModel oficial): as linhas de COLECAO e de
// CATALOGO da tabela, NA ORDEM DELA — que e a ordem efetiva da home (a ordem
// local da pessoa quando existe, a da conta quando nao). Linhas do app ficam
// de fora: a lista oficial nao as tem.
typedef struct {
  char chave[FIL_CHAVE];
  char titulo[FIL_TITULO + 80];  // h2: "Nome" (colecao) ou "Nome - Tipo"
  char sub[96];                  // addon, ou "N folders" da colecao
  int  oculta;                   // "Disabled on Home" (fil_linha_oculta composta)
  int  colecao;                  // linha de colecao (chave collection_*)
  int  temReorder;               // a col 0 existe nesta linha
} CataItem;

static CataItem itens[FIL_MAX];
static int      nItens;
static int      aberto;
static int      sair;

// Foco singleton (o focusRow/focusCol oficial: Number.isFinite(this.focusRow)
// ? this.focusRow : 0, catalogOrderScreen.js:44-46 — sobrevive ao unmount e
// normalizeFocus grampa para o que existe na montagem).
static int focoLinha, focoCol;

// A sessao (reorderSession.js): a chave da linha em movimento (chave e
// estavel; indice na tabela nao, a descoberta registra em paralelo), o indice
// DELA quando comecou (o cancelamento volta exato) e quantos passos dados.
static int  sesEm;
static char sesChave[FIL_CHAVE];
static int  sesOrigem;
static int  sesPassos;

// O toast do pino (showPinnedNotice): 3000 ms, em cena ate o prazo.
static char     avisoTexto[128];
static unsigned avisoAte;

// Onde a lista rolou (o scroll do .catalog-order-main; sem barra, como o CSS).
static float scrollY;

static void sessaoTerminar(int confirmou);

// A contagem de pastas de uma colecao (col_grupo_chave preenche indices; o
// desenho so quer o numero, e a folha de Ajustes nao lista pastas).
static int pastasDaColecao(const char *chave) {
  static int buf[COL_MAX];
  return col_grupo_chave(chave, buf, COL_MAX);
}

static int acharFil(const char *chave) {
  int i, n = fil_n();
  if (!chave) return -1;
  for (i = 0; i < n; i++)
    if (!strcmp(fil_chave(i), chave)) return i;
  return -1;
}

// O PINO. O oficial tranca a colecao com pinToTop (homeCatalogs.js:227). O
// store nativo nao tem pino em lugar nenhum — enquanto nao tiver, NENHUMA
// linha nasce trancada e o cadeado/toasto ficam em cena so por este portao.
static int trancada(const char *chave) {
  (void)chave;
  return 0;
}

// O modelo de um item: o h2 oficial e `${catalogName} - ${type}` nos
// catalogos (toDisplayTypeLabel) e so o nome nas colecoes
// (homeCatalogs.js:199/222); o sub e o addon, ou "N folders"
// (homeCatalogs.js:220: 1 e singular, o resto plural).
static void itemDeLinha(CataItem *it, int i) {
  const char *conteudo;
  snprintf(it->chave, FIL_CHAVE, "%s", fil_chave(i));
  it->colecao = fil_linha_origem(i) == FIL_ORIGEM_COLECAO;
  it->oculta = fil_linha_oculta(i);
  conteudo = fil_linha_conteudo(i);
  if (it->colecao || !conteudo[0]) {
    // O h2 oficial e sempre "Nome - Tipo" (catalogOrderScreen.js:262), com o
    // tipo "collection" capitalizado nas colecoes; em EN o sufixo entra como
    // no frame oficial. Em PT o store ja entrega a palavra localizada dos
    // catalogos e a colecao ficava sem sufixo (residuo registrado).
    if (it->colecao && ajustes_idioma_ingles())
      snprintf(it->titulo, sizeof it->titulo, "%s - Collection", fil_titulo(i));
    else
      snprintf(it->titulo, sizeof it->titulo, "%s", fil_titulo(i));
  } else if (ajustes_idioma_ingles()) {
    // fil_linha_conteudo fala PT ("Filmes"/"Séries"); o label oficial EN e
    // toDisplayTypeLabel: "Movie"/"Series" (homeCatalogs.js:147-153).
    const char *tipo = !strcmp(conteudo, "Filmes") ? "Movie"
                     : !strcmp(conteudo, "Séries") ? "Series" : conteudo;
    snprintf(it->titulo, sizeof it->titulo, "%s - %s", fil_titulo(i), tipo);
  } else {
    snprintf(it->titulo, sizeof it->titulo, "%s - %s", fil_titulo(i), conteudo);
  }
  if (it->colecao) {
    int n = pastasDaColecao(it->chave);
    snprintf(it->sub, sizeof it->sub, n == 1 ? "1 folder" : "%d folders", n);
  } else {
    snprintf(it->sub, sizeof it->sub, "%s", fil_linha_addon(i));
  }
  // A col 0 (reordenar) existe na LIGADA nao trancada. A oculta fica sem ela:
  // o store nao tem primitiva para reordenar ocultas (fil_mover pula por cima
  // delas) e o cancelamento da sessao nao sabe devolve-las ao lugar — a mesma
  // mecanica do oficial, que tira o controle das linhas que nao se movem (as
  // de pino).
  it->temReorder = !it->oculta && !trancada(it->chave);
}

static void reconstruir(void) {
  int i, n = fil_n();
  nItens = 0;
  for (i = 0; i < n && nItens < FIL_MAX; i++) {
    int origem = fil_linha_origem(i);
    if (origem != FIL_ORIGEM_CATALOGO && origem != FIL_ORIGEM_COLECAO) continue;
    itemDeLinha(&itens[nItens++], i);
  }
}

// normalizeFocus oficial (catalogOrderScreen.js:133-137): a linha que existe,
// senao a primeira; a coluna que existe na linha, senao a primeira dela — e a
// primeira coluna da LIGADA e a 0, da OCULTA e a 1 (so o toggle).
static int colValida(int linha, int col) {
  return linha >= 0 && linha < nItens &&
         (col == 1 || (col == 0 && itens[linha].temReorder));
}

static void normalizarFoco(void) {
  if (nItens < 1) { focoLinha = 0; return; }
  if (focoLinha >= nItens || focoLinha < 0) focoLinha = 0;
  if (!colValida(focoLinha, focoCol))
    focoCol = itens[focoLinha].temReorder ? 0 : 1;
}

// A reacao da folha de Ajustes a qualquer mudanca (fileirasReagir,
// ajustes.c:8403): a escolha local fica protegida do push da conta e a
// descoberta remonta as fileiras — a home refaz a ordem na hora.
static void reagir(void) {
  sync_proteger_ajustes_locais();
  desc_remontar_fileiras();
}

// --- CICLO ---------------------------------------------------------------------
int catalogos_iniciar(void) {
  // O mount oficial recusa o Essential antes de tudo
  // (catalogOrderScreen.js:41-44): volta para a rota plugin. Aqui: a tela nem
  // abre, e o app fica na TELA_ADDONS (o replaceHistory oficial).
  if (experiencia_modo() == EXP_MODO_ESSENCIAL) return 0;
  aberto = 1;
  sair = 0;
  sesEm = 0;
  sesChave[0] = 0;
  sesOrigem = -1;
  sesPassos = 0;
  avisoAte = 0;
  scrollY = 0.0f;                 // o scroll da pagina oficial recomeca
  reconstruir();
  normalizarFoco();               // o foco NAO recomeca: e singleton
  return 1;
}

int catalogos_quer_sair(void) { int v = sair; sair = 0; return v; }

int  catalogos_itens_n(void)       { return nItens; }
const char *catalogos_item_chave(int i) {
  return i >= 0 && i < nItens ? itens[i].chave : NULL;
}
const char *catalogos_item_titulo(int i) {
  return i >= 0 && i < nItens ? itens[i].titulo : NULL;
}
const char *catalogos_item_sub(int i) {
  return i >= 0 && i < nItens ? itens[i].sub : NULL;
}
int  catalogos_item_oculta(int i)  { return i >= 0 && i < nItens ? itens[i].oculta : 0; }
int  catalogos_item_colecao(int i) { return i >= 0 && i < nItens ? itens[i].colecao : 0; }
int  catalogos_item_tem_reorder(int i) {
  return i >= 0 && i < nItens ? itens[i].temReorder : 0;
}
int  catalogos_foco_linha(void) { return focoLinha; }
int  catalogos_foco_col(void)   { return focoCol; }
int  catalogos_em_sessao(void)  { return sesEm; }
int  catalogos_sessao_linha(void) {
  int i;
  if (!sesEm) return -1;
  for (i = 0; i < nItens; i++)
    if (!strcmp(itens[i].chave, sesChave)) return i;
  return -1;
}
const char *catalogos_aviso(void)      { return avisoAte ? avisoTexto : NULL; }
const char *catalogos_aviso_pino(void) { return CAT_TXT_AVISO; }
const char *catalogos_titulo(void)     { return CAT_TXT_TITULO; }
const char *catalogos_subtitulo(void)  { return CAT_TXT_SUB; }
const char *catalogos_vazio(void)      { return CAT_TXT_VAZIO; }

// --- SESSAO (reorderSession.js + catalogOrderScreen.js:172-232) ----------------
// startReorder: a linha trancada so mostra o aviso de 3000 ms e fica onde
// esta; a que se move comeca a sessao com o foco nela, col 0. Cada passo e um
// fil_mover do store, que grava na hora — como o setOrder oficial, que
// persiste a cada troca.
static void sessaoComecar(int linha) {
  if (trancada(itens[linha].chave)) {
    snprintf(avisoTexto, sizeof avisoTexto, "%s", CAT_TXT_AVISO);
    avisoAte = SDL_GetTicks() + CAT_AVISO_MS;
    return;
  }
  sesEm = 1;
  snprintf(sesChave, FIL_CHAVE, "%s", itens[linha].chave);
  sesOrigem = acharFil(sesChave);
  sesPassos = 0;
  focoLinha = linha;
  focoCol = 0;
}

// moveReorder (catalogOrderScreen.js:186-204): troca com a vizinha e o foco
// SEGUE a linha em movimento. O store devolve o indice novo (o mesmo quando
// nao deu para mover: fim da tabela, sem vizinha ligada na direcao).
static void sessaoMover(int dir) {
  int idx = acharFil(sesChave), novo;
  if (idx < 0) { sessaoTerminar(1); return; }
  novo = fil_mover(idx, dir);
  if (novo == idx) return;
  sesPassos++;
  reconstruir();
  focoLinha = catalogos_sessao_linha();
  if (focoLinha < 0) { sessaoTerminar(1); return; }  // a chave sumiu da tabela
  focoCol = 0;
}

// finishReorder (Enter) e o cancelamento (Back consumido). O store ja gravou
// cada passo; o cancelamento desfaz a caminhada de volta ao indice de origem
// (a linha em sessao e ligada, e o fil_mover dela troca sempre com a proxima
// ligada — os passos de volta reconstroem o caminho exato, como o restore do
// oficial). Confirmou e mexeu: reagir, que a ordem ficou.
static void sessaoTerminar(int confirmou) {
  char chave[FIL_CHAVE];
  int cur, guarda = FIL_MAX + 1;
  if (!sesEm) return;
  snprintf(chave, FIL_CHAVE, "%s", sesChave);
  cur = acharFil(chave);
  if (!confirmou) {
    while (cur != sesOrigem && cur >= 0 && guarda-- > 0) {
      int novo = fil_mover(cur, sesOrigem > cur ? 1 : -1);
      if (novo == cur) break;      // nao andou: nao insista
      cur = novo;
    }
  }
  sesEm = 0;
  sesChave[0] = 0;
  sesOrigem = -1;
  if (confirmou && sesPassos > 0) reagir();
  sesPassos = 0;
  reconstruir();
  if (!confirmou) {   // o foco volta para a linha restaurada, no controle dela
    int i;
    focoLinha = 0;
    for (i = 0; i < nItens; i++)
      if (!strcmp(itens[i].chave, chave)) { focoLinha = i; break; }
    normalizarFoco();
  }
}

// --- TECLAS ---------------------------------------------------------------------
// onKeyDown oficial (catalogOrderScreen.js:346-398): em sessao, 38/40 movem a
// linha em sessao, 37/39 nao fazem nada e o 13 confirma (ignora repeticao —
// `if (event.repeat) return` do oficial); o Back cancela e e consumido
// (consumeBackRequest:212-232). Fora da sessao, 38/40/37/39 movem o foco pelo
// grid de colunas da linha (moveFocus) e o 13 aciona (tambem sem repeticao).
void catalogos_evento(const SDL_Event *e) {
  SDL_Keycode k;
  if (!aberto) return;
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;

  if (k == SDLK_AC_BACK || k == SDLK_ESCAPE || k == SDLK_BACKSPACE) {
    if (sesEm) { sessaoTerminar(0); return; }   // Back de cancelamento: fica
    sair = 1;
    return;
  }
  if (sesEm) {
    switch (k) {
      case SDLK_UP:   sessaoMover(-1); break;
      case SDLK_DOWN: sessaoMover(1);  break;
      case SDLK_LEFT: case SDLK_RIGHT: break;    // oficiais: nada em sessao
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) return;
        sessaoTerminar(1);
        break;
      default: break;
    }
    return;
  }
  switch (k) {
    case SDLK_UP:
      if (focoLinha > 0) { focoLinha--; normalizarFoco(); }
      break;
    case SDLK_DOWN:
      if (focoLinha < nItens - 1) { focoLinha++; normalizarFoco(); }
      break;
    case SDLK_LEFT:
    case SDLK_RIGHT:
      { int dir = k == SDLK_LEFT ? -1 : 1;
        if (colValida(focoLinha, focoCol + dir)) focoCol += dir; }
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER: {
      int idx;
      if (e->key.repeat) return;
      if (focoLinha < 0 || focoLinha >= nItens) return;
      if (focoCol == 0) { sessaoComecar(focoLinha); return; }
      idx = acharFil(itens[focoLinha].chave);
      if (idx < 0) return;
      if (itens[focoLinha].oculta) fil_alternar(idx);  // Enable: religa NO LUGAR
      else                     fil_remover(idx);       // Disable: a porta da folha
      reagir();
      reconstruir();
      normalizarFoco();
      break;
    }
    default: break;
  }
}

void catalogos_atualizar(float dt, Uint32 agora) {
  (void)dt;
  if (!aberto) return;
  if (avisoAte && (unsigned)agora >= avisoAte) { avisoAte = 0; avisoTexto[0] = 0; }
}

// --- DESENHO ---------------------------------------------------------------------
// Altura do cartao: o padding (80) + a copia, que manda sobre as acoes (88):
// h2 48 + 8 + sub 32 (+ 8 + 32 da linha "Disabled on Home").
static float cartaoAltura(const CataItem *it) {
  float copia = 48.0f + CAT_H2_VAO + 32.0f;
  if (it->oculta) copia += CAT_H2_VAO + 32.0f;
  return 2.0f * CAT_CARTAO_PAD + copia;
}

static void cartaoDesenhar(const CataItem *it, float x, float y, float w,
                           int emSessao, int emMovimento, int focado, int col) {
  float h = cartaoAltura(it), raio = CAT_CARTAO_RAIO / h;
  // O cartao: fundo #222222; em movimento, o anel branco do is-moving no
  // cartao inteiro (components-66.css:71-73).
  gfx_cor((GfxRect){ x, y, w, h }, raio, CAT_CARTAO, CAT_CARTAO, CAT_CARTAO, 1.0f);
  if (emMovimento) gfx_anel((GfxRect){ x, y, w, h }, raio, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);

  { // AS ACOES primeiro na medida (a copia corta na borda delas): da direita
    // para a esquerda (a ordem do DOM oficial: reorder, depois toggle — o
    // toggle encosta na borda). Na sessao, as OUTRAS linhas ficam
    // is-disabled (#4d4d4d) e sem foco; a linha em movimento troca o icone
    // pelo check + "Done" (components-66.css:62-69). O botao de reordenar e
    // min-width 108 e CRESCE com o grupo icone+rotulo (padding 0 24, gap 10):
    // com "Done" ele passa de 108 — fixo, o rotulo vazava ~28px para fora.
    float x2 = x + w - CAT_CARTAO_PAD;
    float dy = y + (h - CAT_ACAO_H) * 0.5f;
    float tinta = emSessao && !emMovimento ? CAT_TER : CAT_SEC;
    float tw = 2.0f * 24.0f + txt_linha(TXT_V2_28,
        it->oculta ? CAT_TXT_LIGAR : CAT_TXT_DESLIGAR, 0, 0, 0, 0).w;
    float feitoW = txt_linha(TXT_V2_24, CAT_TXT_PRONTO, 0, 0, 0, 0).w;
    float rw = CAT_ACAO_W;
    GfxRect tg;
    int temReorder = it->temReorder || emMovimento;
    if (tw < CAT_ACAO_W) tw = CAT_ACAO_W;
    if (emMovimento) {
      float grupo = CAT_ACAO_ICONE + 10.0f + feitoW;
      float precisa = grupo + 2.0f * 24.0f;
      if (precisa > rw) rw = precisa;
    }
    tg = (GfxRect){ x2 - tw, dy, tw, CAT_ACAO_H };

  { // A COPIA (h2 32/700, sub 24/400, marcado 24/400 em #cf6679), cortada na
    // borda das acoes: o oficial tem a copia em flex:1 min-width:0 (quebra em
    // duas linhas e o cartao cresce); sem o corte, um nome longo de catalogo
    // pintava por cima dos botoes. Cortar e o resido registrado.
    float cy = y + CAT_CARTAO_PAD;
    float copiaW = (temReorder ? tg.x - CAT_ACOES_VAO - rw : tg.x - CAT_ACOES_VAO)
                 - (x + CAT_CARTAO_PAD) - 24.0f;
    TxtLinha t;
    if (copiaW < 40.0f) copiaW = 40.0f;
    t = txt_linha_corta(TXT_V3_GRP, it->titulo, 255, 255, 255, 255, (int)copiaW);
    txt_desenhar_alpha(t, x + CAT_CARTAO_PAD, cy, 1.0f);
    cy += 48.0f + CAT_H2_VAO;
    t = txt_linha_corta(TXT_V2_24, it->sub, 179, 179, 179, 255, (int)copiaW);
    txt_desenhar_alpha(t, x + CAT_CARTAO_PAD, cy, 1.0f);
    if (it->oculta) {
      t = txt_linha_corta(TXT_V2_24, "Disabled on Home", 207, 102, 121, 255, (int)copiaW);
      txt_desenhar_alpha(t, x + CAT_CARTAO_PAD, cy + 32.0f + CAT_H2_VAO, 1.0f);
    }
  }
    { int f = focado && col == 1 && !emSessao;
      float fundo = f ? CAT_FOCO : CAT_CARTAO;
      gfx_cor(tg, CAT_CARTAO_RAIO / CAT_ACAO_H, fundo, fundo, fundo, 1.0f);
      if (f) gfx_anel(tg, CAT_CARTAO_RAIO / CAT_ACAO_H, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);
      { // O toggle: focado no estado ligado fica #cf6679; no is-disabled-state
        // (a linha oculta, o "Enable") fica o verde #4caf50 FOCADO OU NAO
        // (components-29.css:32-43). Em sessao, as outras linhas sao
        // is-disabled (#4d4d4d tambem no toggle, components-29.css:27-30).
        int r = 179, g = 179, b = 179;
        if (emSessao && !emMovimento) { r = 77; g = 77; b = 77; }
        else if (it->oculta) { r = 76; g = 175; b = 80; }
        else if (f) { r = 207; g = 102; b = 121; }
        { TxtLinha s = txt_linha(TXT_V2_28,
                                 it->oculta ? CAT_TXT_LIGAR : CAT_TXT_DESLIGAR,
                                 r, g, b, 255);
          txt_desenhar_alpha(s, tg.x + (tg.w - s.w) * 0.5f,
                             tg.y + (tg.h - s.h) * 0.5f, 1.0f); } }
    }
    if (temReorder) {
      GfxRect rg = (GfxRect){ tg.x - CAT_ACOES_VAO - rw, dy, rw, CAT_ACAO_H };
      int f = (focado && col == 0 && !emSessao) || emMovimento;
      float fundo = f ? CAT_FOCO : CAT_CARTAO;
      // O grupo e centrado no botao (justify-content:center): icone sozinho
      // no meio dos 108; check+Done centrados na largura que cresceu.
      float grupoW = emMovimento ? CAT_ACAO_ICONE + 10.0f + feitoW
                                 : CAT_ACAO_ICONE;
      float gx = rg.x + (rg.w - grupoW) * 0.5f;
      gfx_cor(rg, CAT_CARTAO_RAIO / CAT_ACAO_H, fundo, fundo, fundo, 1.0f);
      if (f) gfx_anel(rg, CAT_CARTAO_RAIO / CAT_ACAO_H, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);
      gfx_icone((GfxRect){ gx, rg.y + (CAT_ACAO_H - CAT_ACAO_ICONE) * 0.5f,
                           CAT_ACAO_ICONE, CAT_ACAO_ICONE },
                emMovimento ? "aj_check" : "aj_rows-3",
                f ? 1.0f : tinta, f ? 1.0f : tinta, f ? 1.0f : tinta, 1.0f);
      if (emMovimento) {
        TxtLinha s = txt_linha(TXT_V2_24, CAT_TXT_PRONTO, 245, 245, 245, 255);
        txt_desenhar_alpha(s, gx + CAT_ACAO_ICONE + 10.0f,
                           rg.y + (CAT_ACAO_H - s.h) * 0.5f, 1.0f);
      }
    }
    // A oculta sem reorder mostra so o vazio da col 0: a caixa transparente do
    // pino oficial (o cadeado mora ali no web; o nativo nao tem o glifo nem a
    // linha trancada — a vaga de 72px fica, para a copia bater).
  }
}

void catalogos_desenhar(Uint32 agora) {
  float x, w;
  int i;
  if (!aberto) return;

  // .catalog-order-shell: a tela inteira em #0d0d0d (sem luz de acento — o
  // CSS dela nao tem gradiente, diferente da tela da experiencia).
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
          CAT_FUNDO, CAT_FUNDO, CAT_FUNDO, 1.0f);

  x = CAT_PAD_X;
  w = NV_TELA_W - 2.0f * CAT_PAD_X;

  // O SCROLL e do .catalog-order-main INTEIRO (titulo + subtitulo + lista
  // rolam juntos, catalogOrderScreen.js:286-291): o cabecalho nao fica
  // preso no topo. Coordenadas de CONTEUDO: titulo em 48 (lh 72), subtitulo
  // em +16 (lh 40), lista em +32 — os avancos sao os line-heights do CSS,
  // nao a altura rasterizada da fonte. ensureVisibility oficial: linha 0
  // zera o scroll; as outras mantem 56px de respiro das bordas do viewport.
  { const float tituloLH = 72.0f, subLH = 40.0f;
    const float listaTopo = CAT_PAD_TOPO + tituloLH + CAT_SUB_VAO + subLH
                          + CAT_LISTA_VAO;   // 208
    float total = 0.0f, pos = 0.0f, focoTopo = 0.0f, focoBase = 0.0f;
    int i2;
    for (i2 = 0; i2 < nItens; i2++) {
      float h = cartaoAltura(&itens[i2]);
      if (i2 == focoLinha) { focoTopo = listaTopo + pos; focoBase = focoTopo + h; }
      pos += h + CAT_GAP;
    }
    total = nItens > 0 ? pos - CAT_GAP : 0.0f;
    if (nItens > 0) {
      const float padVis = 56.0f;
      float conteudoFim = listaTopo + total + 48.0f + CAT_PAD_BASE;
      float maxScroll = conteudoFim - NV_TELA_H;
      if (maxScroll < 0.0f) maxScroll = 0.0f;
      if (focoLinha == 0) scrollY = 0.0f;
      else {
        if (focoTopo - scrollY < padVis) scrollY = focoTopo - padVis;
        if (focoBase - scrollY > NV_TELA_H - padVis)
          scrollY = focoBase - (NV_TELA_H - padVis);
      }
      if (scrollY > maxScroll) scrollY = maxScroll;
      if (scrollY < 0.0f) scrollY = 0.0f;
    } else {
      scrollY = 0.0f;
    }

    if (nItens < 1) {   // .catalog-order-empty: 32/48 regular secundaria
      TxtLinha t = txt_linha(TXT_V3_VAL, catalogos_vazio(), 179, 179, 179, 255);
      txt_desenhar_alpha(t, x, listaTopo - scrollY, 1.0f);
    } else {
      gfx_recorte(x, 0.0f, w, NV_TELA_H);
      { float cy = listaTopo - scrollY;
        int sesLinha = catalogos_sessao_linha();
        for (i = 0; i < nItens; i++) {
          float h = cartaoAltura(&itens[i]);
          if (cy + h >= -40.0f && cy <= NV_TELA_H + 40.0f)
            cartaoDesenhar(&itens[i], x, cy, w, sesEm, i == sesLinha,
                           i == focoLinha, focoCol);
          cy += h + CAT_GAP;
        } }
      gfx_sem_recorte();
    }
    { TxtLinha t = txt_linha(TXT_TITULO2, catalogos_titulo(), 255, 255, 255, 255);
      txt_desenhar_alpha(t, x, CAT_PAD_TOPO - scrollY, 1.0f); }
    { TxtLinha t = txt_linha(TXT_V2_28, catalogos_subtitulo(), 179, 179, 179, 255);
      txt_desenhar_alpha(t, x, CAT_PAD_TOPO + tituloLH + CAT_SUB_VAO - scrollY, 1.0f); }
  }

  if (avisoAte) {   // .catalog-order-pinned-notice: pilula centrada no fundo
    TxtLinha t = txt_linha(TXT_V2_24, avisoTexto, 255, 255, 255, 255);
    float pw = 2.0f * 24.0f + t.w, ph = 2.0f * 16.0f + 32.0f;
    GfxRect p = (GfxRect){ (NV_TELA_W - pw) * 0.5f,
                           NV_TELA_H - CAT_AVISO_BASE - ph, pw, ph };
    gfx_cor(p, 16.0f / ph, CAT_CARTAO, CAT_CARTAO, CAT_CARTAO, 1.0f);
    gfx_anel(p, 16.0f / ph, 1.0f, CAT_MARCADO, CAT_MARCADO, CAT_MARCADO, 1.0f);
    txt_desenhar_alpha(t, p.x + 24.0f, p.y + 16.0f + (32.0f - t.h) * 0.5f, 1.0f);
  }
  (void)agora;
}
#endif
