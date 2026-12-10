// TELA "ADD-ON ORDER" (checkpoint 15) — o equivalente nativo de
// js/ui/screens/plugin/addonOrderScreen.js. Modulo proprio e fechado, no
// padrao da tela de catalogos (catalogos.c): estado, copia official (os
// fallbacks em ingles do proprio arquivo official, regra CLONE-01), as teclas
// do onKeyDown oficial (addonOrderScreen.js:253-290), a sessao de reordenar
// (reorderSession.js, o TvReorderList "OK move, OK de novo salva") e a
// persistencia pela configuracao do fontefalha — o store nativo da ordem dos
// addons, o mesmo que a folha "Ordem dos add-ons" dos Ajustes edita
// (ajustes.c:faMover chama fontefalha_addon_mover do mesmo jeito).
//
// MAPA DO OFICIAL PARA O STORE NATIVO (cada porta, e o que nao tem porta):
//   addonRepository.getInstalledAddons()  -> os addons LIGADOS do addons.c
//                                            (addons_ativo), o mesmo filtro
//                                            que a tela de consulta usa.
//   addonRepository.setAddonOrder(urls)   -> a ordem da configuracao do
//                                            fontefalha (fontefalha_addon_mover
//                                            por passo, publicar grava na
//                                            hora). O oficial grava a lista
//                                            local do perfil e avisa os
//                                            ouvintes; o nativo grava a ordem
//                                            que a politica de fonte e o
//                                            desempate de streams usam
//                                            (fontefalha.c:424,
//                                            streams.c:816) — e a MESMA folha
//                                            dos Ajustes, entao as duas telas
//                                            mostram e editam a mesma coisa.
//   ordem da LISTA da descoberta          -> NAO EXISTE escritor local: a
//                                            lista vem da conta
//                                            (addons_definir_lista) e o sync
//                                            so puxa. Lacuna registrada; a
//                                            tela edita a ordem local, que e
//                                            a que o app usa para priorizar.
//   addonRepository.canEdit()             -> NAO EXISTE no nativo (cada perfil
//                                            tem a propria lista e a propria
//                                            configuracao). Sem portao.
//   version do cartao ("v1.2.3")          -> o addons.c guarda o "version"
//                                            do ultimo manifesto lido
//                                            (addons_versao_manifesto); sem
//                                            manifesto a linha some, como o
//                                            oficial sem version.
//   isSavingOrder                         -> a gravacao nativa e sincrona;
//                                            nao ha janela assincrona para
//                                            engolir. A sessao inteira e so
//                                            PREVIA: o store so muda no
//                                            confirmar (transacao com voltas
//                                            inversas se uma gravacao falhar).
//
// MEDIDAS: components-66.css:145-178 (.addon-order-card 40/24, h2 32/48,
// p 24), components-28.css:369-449 (.catalog-order-shell/main/title/subtitle/
// list) e components-29.css (as acoes), a 1920x1080 com as cores de base.css
// (--bg-color #0d0d0d, --card-bg #222222, --focus-bg #303030, --focus-color
// #fff, --text-secondary #b3b3b3).
#ifdef NV_TPK_NUVIO_HOME
#include "ordemaddons.h"
#include "addons.h"
#include "fontefalha.h"
#include "sync.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

// --- COPIA OFFICIAL -----------------------------------------------------------
// addonOrderScreen.js:113-118 e 132 (os fallbacks de t(); nenhuma destas
// chaves existe em idioma_tab.h — regra CLONE-01, como as da rota plugin).
#define OA_TXT_TITULO "Add-on order"
#define OA_TXT_SUB    "Controls which add-on is asked for sources first."
#define OA_TXT_VAZIO  "No add-ons installed."
#define OA_TXT_PRONTO "Done"

// --- CORES (base.css + components-66) ----------------------------------------
#define OA_FUNDO   0.051f   // #0d0d0d  --bg-color
#define OA_CARTAO  0.133f   // #222222  --card-bg
#define OA_FOCO    0.188f   // #303030  --focus-bg
#define OA_SEC     0.702f   // #b3b3b3  --text-secondary

// --- MEDIDAS (px a 1920x1080) ---------------------------------------------------
#define OA_PAD_X        96.0f    // .catalog-order-main padding 48px 96px 128px
#define OA_PAD_TOPO     48.0f
#define OA_PAD_BASE     128.0f
#define OA_SUB_VAO      16.0f    // .catalog-order-subtitle margin 16px 0 0
#define OA_LISTA_VAO    32.0f    // .catalog-order-list margin-top 32px
// Entrelinhas do titulo/subtitulo (components-28.css:387-399: 56/72 e 28/40).
// O avanco usa a line-height do CSS, nao a altura da fonte nativa: medido na
// captura oficial o 1o cartao comeca em y=208 (48+72+16+40+32); com t.h a
// lista nascia 10px acima.
#define OA_TITULO_LH    72.0f
#define OA_SUB_LH       40.0f
#define OA_GAP          32.0f    // gap da lista
#define OA_CARTAO_PAD   40.0f    // .addon-order-card padding 40px
#define OA_CARTAO_RAIO  24.0f    // border-radius 24px
#define OA_H2           48.0f    // .addon-order-copy h2 line-height 48px
// O <p> da versao (components-66.css:171): margem 4px e linha de 36px —
// medido na captura oficial 15-addon-order.png: cartao de 168px com versao
// (80 de padding + 48 do h2 + 4 + 36), 128px sem ela.
#define OA_VERSAO_MARGEM 4.0f
#define OA_VERSAO_LH     36.0f
#define OA_ACAO_W       108.0f   // .catalog-order-action min-width
#define OA_ACAO_H       88.0f    // min-height
#define OA_ACAO_ICONE   44.0f    // .material-icons 44px
// O glifo de reordenar da captura oficial (15-addon-order.png): quatro barras
// de 32x4px com passo ~7.33px (26px no total), centradas no botao — NAO o
// swap_vert generico que o nativo desenhava (aj_arrow-up-down).
#define OA_REORDER_W    32.0f
#define OA_REORDER_BAR  4.0f
#define OA_REORDER_ALT  26.0f
// Deslocamentos de tinta medidos na captura oficial 1920x1080 vs nativo:
// titulo -1px, subtitulo -3px, nome do cartao -3px (a altura da tinta e a
// mesma; e o respiro da superficie da fonte SDL vs o half-leading do CSS).
#define OA_TITULO_DY    1.0f
#define OA_SUB_DY       3.0f
#define OA_NOME_DY      3.0f
// Calha da barra de rolagem classica (15px) que o .catalog-order-main com
// overflow-y:auto reserva quando a lista estoura a janela: na captura
// oficial a borda direita do cartao e x=1808 (=1920-96-15), nao 1824.
#define OA_BARRA_W      15.0f

// --- MODELO ---------------------------------------------------------------------
// O snapshot da montagem (loadAddons oficial): os addons LIGADOS, na ordem da
// configuracao do fontefalha. `pos` e a posicao DELA (a chave estavel e o
// hash; indice do modelo nao, a lista muda a cada passo).
typedef struct {
  char chave[FONTEFALHA_CHAVE];
  char nome[64];
  char versao[24];   // "version" do manifesto; "" omite a linha do cartao
  int  pos;
} OaItem;

static OaItem itens[FONTEFALHA_MAX_ADDONS];
static int    nItens;
static int    aberto;
static int    sair;

// Foco singleton (o focusIndex oficial: Number.isFinite(this.focusIndex) ?
// this.focusIndex : 0, addonOrderScreen.js:34 — sobrevive ao unmount e
// applyFocus grampa para o que existe na montagem).
static int focoLinha;

// A sessao (reorderSession.js): a chave da linha em movimento, o indice DELA
// na lista VISIVEL quando comecou (o cancelamento volta exato) e o snapshot
// dessa lista. Nada e gravado no store enquanto a sessao esta aberta: `itens`
// e a previa.
static int  sesEm;
static char sesChave[FONTEFALHA_CHAVE];
static int  sesOrigem;
static OaItem sesAntes[FONTEFALHA_MAX_ADDONS];
static int  sesNAntes;

// Onde a lista rolou (o scroll do .catalog-order-main; sem barra, como o CSS).
static float scrollY;

static void sessaoTerminar(int confirmou);
static int  confirmarOrdem(void);

// O registro da folha dos Ajustes (faMontar, ajustes.c:9027): a ordem da
// configuracao preserva as posicoes existentes e poe os novos no fim.
static void registrar(void) {
  char chave[FONTEFALHA_MAX_ADDONS][FONTEFALHA_CHAVE];
  const char *ptr[FONTEFALHA_MAX_ADDONS];
  int i, n = 0;
  for (i = 0; i < addons_n() && n < FONTEFALHA_MAX_ADDONS; i++) {
    const char *base = addons_base(i);
    if (!base || !base[0]) continue;
    fontefalha_addon_chave(base, chave[n], sizeof chave[n]);
    ptr[n] = chave[n];
    n++;
  }
  fontefalha_addons_registrar(ptr, n);
}

static int posicaoDe(const char *chave) {
  return fontefalha_addon_posicao(chave);
}

// O modelo de um item: nome e a versao do manifesto (o <p> "v1.2.3" do
// cartao oficial; sem manifesto lido a versao e "" e a linha some).
static void itemDeAddon(OaItem *it, int i) {
  const char *base = addons_base(i);
  memset(it, 0, sizeof *it);
  fontefalha_addon_chave(base, it->chave, sizeof it->chave);
  snprintf(it->nome, sizeof it->nome, "%s", addons_nome(i));
  snprintf(it->versao, sizeof it->versao, "%s", addons_versao_manifesto(i));
  it->pos = posicaoDe(it->chave);
}

// A ordem EFETIVA e a da configuracao (posicao), como a folha dos Ajustes
// ordena (ajustes.c:9038-9043); quem nao tem posicao (nao deveria acontecer
// apos registrar) toca depois de todos, como a folha documenta.
static void reconstruir(void) {
  int i, n = addons_n();
  nItens = 0;
  for (i = 0; i < n && nItens < FONTEFALHA_MAX_ADDONS; i++) {
    if (!addons_ativo(i)) continue;      // getInstalledAddons: so os ligados
    itemDeAddon(&itens[nItens++], i);
  }
  for (i = 1; i < nItens; i++) {
    OaItem item = itens[i];
    int j = i, pi = item.pos < 0 ? FONTEFALHA_MAX_ADDONS + 1 : item.pos;
    while (j > 0) {
      int pj = itens[j - 1].pos < 0 ? FONTEFALHA_MAX_ADDONS + 1 : itens[j - 1].pos;
      if (pj <= pi) break;
      itens[j] = itens[j - 1];
      j--;
    }
    itens[j] = item;
  }
}

static int acharItem(const char *chave) {
  int i;
  if (!chave) return -1;
  for (i = 0; i < nItens; i++)
    if (!strcmp(itens[i].chave, chave)) return i;
  return -1;
}

// applyFocus oficial (:133-137): o indice grampa para uma linha que exista.
static void normalizarFoco(void) {
  if (nItens < 1) { focoLinha = 0; return; }
  if (focoLinha >= nItens || focoLinha < 0) focoLinha = 0;
}

// --- CICLO ---------------------------------------------------------------------
int ordemaddons_iniciar(void) {
  // O mount oficial nao tem portao de modo: carrega e mostra. O registro e o
  // mesmo da folha dos Ajustes (novos addons entram no fim da ordem).
  aberto = 1;
  sair = 0;
  sesEm = 0;
  sesChave[0] = 0;
  sesOrigem = -1;
  sesNAntes = 0;
  scrollY = 0.0f;                 // o scroll da pagina oficial recomeca
  registrar();
  reconstruir();
  normalizarFoco();               // o foco NAO recomeca: e singleton
  return 1;
}

int ordemaddons_quer_sair(void) { int v = sair; sair = 0; return v; }

int  ordemaddons_itens_n(void) { return nItens; }
const char *ordemaddons_item_chave(int i) {
  return i >= 0 && i < nItens ? itens[i].chave : NULL;
}
const char *ordemaddons_item_nome(int i) {
  return i >= 0 && i < nItens ? itens[i].nome : NULL;
}
const char *ordemaddons_item_versao(int i) {
  return i >= 0 && i < nItens ? itens[i].versao : NULL;
}
int  ordemaddons_foco(void)     { return focoLinha; }
int  ordemaddons_em_sessao(void) { return sesEm; }
int  ordemaddons_sessao_linha(void) {
  return sesEm ? acharItem(sesChave) : -1;
}
const char *ordemaddons_titulo(void)    { return OA_TXT_TITULO; }
const char *ordemaddons_subtitulo(void) { return OA_TXT_SUB; }
const char *ordemaddons_vazio(void)     { return OA_TXT_VAZIO; }

// --- SESSAO (reorderSession.js + addonOrderScreen.js:155-232) -------------------
// startReorder: o OK na linha comeca a sessao com o foco nela. O store NAO e
// tocado ao comecar — so `itens` (a previa) muda ao mover. O cancel restaura o
// snapshot inteiro sem uma escrita; o confirmar aplica a ordem de uma vez.
static void sessaoComecar(int linha) {
  if (linha < 0 || linha >= nItens) return;
  sesEm = 1;
  snprintf(sesChave, sizeof sesChave, "%s", itens[linha].chave);
  sesOrigem = linha;
  sesNAntes = nItens;
  if (sesNAntes > 0) memcpy(sesAntes, itens, sizeof(OaItem) * (size_t)sesNAntes);
  focoLinha = linha;
}

// moveReorder (addonOrderScreen.js:186-204): troca com a vizinha DA LISTA e o
// foco SEGUE a linha em movimento. A troca e so na previa: o store continua na
// ordem antiga (inclusive a politica de fontes) ate o Enter confirmar.
static void sessaoMover(int dir) {
  int iCur = acharItem(sesChave), alvo;
  if (iCur < 0) { sessaoTerminar(1); return; }
  alvo = iCur + dir;
  if (alvo < 0 || alvo >= nItens) return;        // borda: nao anda
  { OaItem tmp = itens[iCur]; itens[iCur] = itens[alvo]; itens[alvo] = tmp; }
  focoLinha = alvo;
}

// A CONFIRMACAO E UMA TRANSACAO NO STORE EXISTENTE: as linhas visiveis
// preenchem as MESMAS vagas que ja ocupavam (as desligadas/antigas ficam no
// lugar, como o merge do finishReorder oficial), e qualquer passo que falhe
// desfaz as trocas ja feitas. Cada `delta` e a distancia direta ate a vaga —
// fontefalha_addon_mover troca as duas pontas e preserva o resto. Devolve
// quantas trocas gravou (0 = ordem igual), ou -1 se falhou e desfez.
typedef struct { char chave[FONTEFALHA_CHAVE]; int delta; } OaTroca;
static int confirmarOrdem(void) {
  FonteFalhaConfig c;
  OaTroca trocas[FONTEFALHA_MAX_ADDONS];
  int vagas[FONTEFALHA_MAX_ADDONS];
  int nVagas = 0, nTrocas = 0, i, k;
  fontefalha_config(&c);
  for (i = 0; i < c.nAddons; i++)
    if (acharItem(c.addon[i].chave) >= 0 && nVagas < FONTEFALHA_MAX_ADDONS)
      vagas[nVagas++] = i;
  if (nVagas != nItens) return -1;               // lista mudou: nao adivinha
  for (k = 0; k < nItens; k++) {
    int cur = posicaoDe(itens[k].chave), delta;
    if (cur < 0) goto falhou;
    if (cur == vagas[k]) continue;
    delta = vagas[k] - cur;
    if (!fontefalha_addon_mover(itens[k].chave, delta)) goto falhou;
    snprintf(trocas[nTrocas].chave, sizeof trocas[nTrocas].chave, "%s",
             itens[k].chave);
    trocas[nTrocas].delta = delta;
    nTrocas++;
  }
  return nTrocas;
falhou:
  while (nTrocas > 0) {                          // volta as trocas ao contrario
    nTrocas--;
    fontefalha_addon_mover(trocas[nTrocas].chave, -trocas[nTrocas].delta);
  }
  return -1;
}

// finishReorder (Enter) e o cancelamento (Back consumido). Confirmou: aplica a
// previa ao store e recarrega; falhou a gravacao, restaura a previa (o store
// ja voltou) e fecha a sessao. Cancelou: restaura o snapshot, sem escrita.
static void sessaoTerminar(int confirmou) {
  char chave[FONTEFALHA_CHAVE];
  int origem = sesOrigem, trocas = -1;
  if (!sesEm) return;
  snprintf(chave, sizeof chave, "%s", sesChave);
  sesEm = 0;
  sesChave[0] = 0;
  sesOrigem = -1;
  if (confirmou) trocas = confirmarOrdem();
  if (trocas >= 0) {
    if (trocas > 0) sync_proteger_ajustes_locais();
    reconstruir();
    focoLinha = acharItem(chave);
    if (focoLinha < 0) focoLinha = origem;
  } else {
    nItens = sesNAntes;                          // previa de volta, exata
    if (nItens > 0) memcpy(itens, sesAntes, sizeof(OaItem) * (size_t)nItens);
    focoLinha = origem;
  }
  sesNAntes = 0;
  normalizarFoco();
}

// --- TECLAS ---------------------------------------------------------------------
// onKeyDown oficial (:253-290): em sessao, 38/40 movem a linha em sessao,
// 37/39 nao fazem nada e o 13 confirma (sem repeticao); o Back cancela e e
// consumido (:290-295). Fora da sessao, 38/40 movem o foco (applyFocus grampa
// nas bordas) e o 13 aciona (sem repeticao); 37/39 nao fazem nada.
void ordemaddons_evento(const SDL_Event *e) {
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
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) return;
      if (focoLinha < 0 || focoLinha >= nItens) return;
      sessaoComecar(focoLinha);
      break;
    default: break;                              // 37/39: nada
  }
}

void ordemaddons_atualizar(float dt, Uint32 agora) {
  (void)dt; (void)agora;
}

// --- DESENHO ---------------------------------------------------------------------
// Altura do cartao: o padding (80) + o h2 (48) + a versao quando o manifesto
// a declarou (4 + 36 = 168 medido na captura oficial; 128 sem ela).
static float cartaoAltura(const OaItem *it) {
  float h = 2.0f * OA_CARTAO_PAD + OA_H2;
  if (it->versao[0]) h += OA_VERSAO_MARGEM + OA_VERSAO_LH;
  return h;
}

static void cartaoDesenhar(const OaItem *it, float x, float y, float w,
                           int emSessao, int emMovimento, int focado) {
  float h = cartaoAltura(it), raio = OA_CARTAO_RAIO / h;
  // O cartao: fundo #222222; em movimento, o anel branco do is-moving no
  // cartao inteiro (components-66.css:155-157).
  gfx_cor((GfxRect){ x, y, w, h }, raio, OA_CARTAO, OA_CARTAO, OA_CARTAO, 1.0f);
  if (emMovimento) gfx_anel((GfxRect){ x, y, w, h }, raio, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);

  { // A COPIA (h2 32/700 + <p> da versao 24px, bloco centrado como o flex
    // do oficial: align-items center na linha inteira).
    float copiaH = OA_H2 + (it->versao[0] ? OA_VERSAO_MARGEM + OA_VERSAO_LH : 0.0f);
    float topoCopia = y + (h - copiaH) * 0.5f;
    TxtLinha t = txt_linha(TXT_V3_LN_B, it->nome, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + OA_CARTAO_PAD,
                       topoCopia + (OA_H2 - t.h) * 0.5f + OA_NOME_DY, 1.0f);
    if (it->versao[0]) {
      char rotulo[32];
      TxtLinha p;
      snprintf(rotulo, sizeof rotulo, "v%s", it->versao);
      p = txt_linha(TXT_V2_24, rotulo, 179, 179, 179, 255);
      txt_desenhar_alpha(p, x + OA_CARTAO_PAD,
                         topoCopia + OA_H2 + OA_VERSAO_MARGEM + (OA_VERSAO_LH - p.h) * 0.5f, 1.0f);
    }
  }

  // A ACAO da direita: o botao de reordenar (components-29.css), que some nas
  // OUTRAS linhas durante a sessao (locked) e vira check + "Done" na linha em
  // movimento (addonOrderScreen.js:71-93).
  if (emSessao && !emMovimento) return;
  {
    float x2 = x + w - OA_CARTAO_PAD;
    float dy = y + (h - OA_ACAO_H) * 0.5f;
    float tw = 2.0f * 24.0f + OA_ACAO_ICONE;
    int f = focado || emMovimento;
    GfxRect rg;
    if (emMovimento)
      tw += 10.0f + txt_linha(TXT_V2_28, OA_TXT_PRONTO, 0, 0, 0, 0).w;
    if (tw < OA_ACAO_W) tw = OA_ACAO_W;
    rg = (GfxRect){ x2 - tw, dy, tw, OA_ACAO_H };
    { float fundo = f ? OA_FOCO : OA_CARTAO;
      gfx_cor(rg, OA_CARTAO_RAIO / OA_ACAO_H, fundo, fundo, fundo, 1.0f);
      if (f) gfx_anel(rg, OA_CARTAO_RAIO / OA_ACAO_H, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f); }
    { // O glifo: as quatro barras do reorder oficial, medidas na captura
      // (32x4, passo ~7.33, centradas no botao de 108x88); em movimento,
      // o check + "Done".
      float cr = f ? (245.0f / 255.0f) : OA_SEC;   // focado: #f5f5f5 medido
      if (emMovimento) {
        gfx_icone((GfxRect){ rg.x + 24.0f, rg.y + (OA_ACAO_H - OA_ACAO_ICONE) * 0.5f,
                             OA_ACAO_ICONE, OA_ACAO_ICONE },
                  "aj_check", cr, cr, cr, 1.0f);
      } else {
        float gx = rg.x + (rg.w - OA_REORDER_W) * 0.5f;
        float gy = rg.y + (OA_ACAO_H - OA_REORDER_ALT) * 0.5f;
        int bi;
        for (bi = 0; bi < 4; bi++)
          gfx_cor((GfxRect){ gx, gy + bi * (OA_REORDER_ALT - OA_REORDER_BAR) / 3.0f,
                             OA_REORDER_W, OA_REORDER_BAR },
                  0.0f, cr, cr, cr, 1.0f);
      }
      if (emMovimento) {
        TxtLinha s = txt_linha(TXT_V2_28, OA_TXT_PRONTO, 245, 245, 245, 255);
        txt_desenhar_alpha(s, rg.x + 24.0f + OA_ACAO_ICONE + 10.0f,
                           rg.y + (OA_ACAO_H - s.h) * 0.5f, 1.0f);
      } }
  }
}

void ordemaddons_desenhar(Uint32 agora) {
  float x, w, y, topoLista, baseLista;
  int i;
  if (!aberto) return;

  // .catalog-order-shell: a tela inteira em #0d0d0d (sem luz de acento — o
  // CSS dela nao tem gradiente, igual a tela de catalogos).
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
          OA_FUNDO, OA_FUNDO, OA_FUNDO, 1.0f);

  x = OA_PAD_X;
  w = NV_TELA_W - 2.0f * OA_PAD_X;
  y = OA_PAD_TOPO;
  { TxtLinha t = txt_linha(TXT_TITULO2, ordemaddons_titulo(), 255, 255, 255, 255);
    txt_desenhar_alpha(t, x, y + OA_TITULO_DY, 1.0f);
    y += OA_TITULO_LH + OA_SUB_VAO; }
  { TxtLinha t = txt_linha(TXT_V2_28, ordemaddons_subtitulo(), 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, y + OA_SUB_DY, 1.0f);
    y += OA_SUB_LH + OA_LISTA_VAO; }

  topoLista = y;
  baseLista = NV_TELA_H - OA_PAD_BASE;
  // Lista estourando a janela: o overflow-y:auto do main reserva a calha
  // classica da barra de rolagem (15px) e os cartoes estreitam por ela.
  if (nItens > 0) {
    float total = 0.0f;
    int i2;
    for (i2 = 0; i2 < nItens; i2++) total += cartaoAltura(&itens[i2]) + OA_GAP;
    total -= OA_GAP;
    if (topoLista + total + 48.0f > baseLista) w -= OA_BARRA_W;
  }
  if (nItens < 1) {   // .catalog-order-empty
    TxtLinha t = txt_linha(TXT_V3_VAL, ordemaddons_vazio(), 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, topoLista, 1.0f);
  } else {
    // O SCROLL segue o foco (a lista oficial rola no main, sem barra), como na
    // tela de catalogos.
    { float total = 0.0f, pos = 0.0f, focoTopo = 0.0f, focoBase = 0.0f, janela;
      int i2;
      for (i2 = 0; i2 < nItens; i2++) {
        float h = cartaoAltura(&itens[i2]);
        if (i2 == focoLinha) { focoTopo = pos; focoBase = pos + h; }
        pos += h + OA_GAP;
      }
      total = pos - OA_GAP;
      janela = baseLista - topoLista;
      if (focoTopo - scrollY < 0.0f) scrollY = focoTopo;
      if (focoBase - scrollY > janela) scrollY = focoBase - janela;
      if (scrollY > total - janela) scrollY = total - janela;
      if (scrollY < 0.0f) scrollY = 0.0f;
    }
    gfx_recorte(x, topoLista - 4.0f, w, baseLista - topoLista + 8.0f);
    { float cy = topoLista - scrollY;
      int sesLinha = ordemaddons_sessao_linha();
      for (i = 0; i < nItens; i++) {
        float h = cartaoAltura(&itens[i]);
        if (cy + h >= topoLista - 40.0f && cy <= baseLista + 40.0f)
          cartaoDesenhar(&itens[i], x, cy, w, sesEm, i == sesLinha,
                         i == focoLinha);
        cy += h + OA_GAP;
      } }
    gfx_sem_recorte();
  }
  (void)agora;
}
#endif
