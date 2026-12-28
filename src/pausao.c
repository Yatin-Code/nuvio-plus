#include "pausao.h"
#include "catalogo.h"
#include "ajustes.h"
#include "gfx.h"
#include "text.h"
#include "sinopse.h"
#include "anim.h"
#include "layout.h"
#include "telefoneui.h"
#include "idioma.h"
#include "relogiofim.h"
#ifdef NV_TPK_NUVIO_HOME
#include "horafmt.h"   // relogio do painel oficial; fora da flag nada muda
#endif
#include "plrui.h"
#include "plrilha.h"
#include "artehero.h"
#include "tex_cache.h"
#define NV_ESCALA_TELA   // o arquivo inteiro mede pela tela virtual (escala.h)
#include "escala.h"
#include "ponteiro.h"
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#ifdef NV_SHOT_HOOKS
#include <stdlib.h>
#endif

// Os cinco segundos do web (playerScreen.js:567). Nao e um numero de gosto: e o
// que separa "parei um instante" de "parei para ler". Encurtar faz o painel
// pular na cara de quem so ajustou o volume.
#define PAUSAO_ESPERA_MS  5000u

// GLASS UI (mockup aprovado em 03/10, quadro "pausa"): o veu e um degrade da
// ESQUERDA (sai o .34 da tela inteira), o titulo e o LOGO, o elenco ganha
// rosto e a barra e a MESMA do OSD (plrui_barra), na margem de 96. A hora vai
// para a pilula da ilha, que diz "Pausado". Tudo ancorado na base: o bloco
// termina a 150 px dela.
#define PAUSAO_X          96.0f    // mesmo recuo do conteudo do player (PLR_MARGEM)
#define PAUSAO_BASE      150.0f    // margem inferior da ficha
#define PAUSAO_LARG      900.0f    // largura da sinopse
#define PAUSAO_LD_SIN     36.0f    // 23 px x 1,55
#define PAUSAO_SIN_LINHAS     3
#define PAUSAO_CHIP_H     56.0f
#define PAUSAO_BARRA_Y   (NV_TELA_H - 90.0f)   // 990 em 1080; tela virtual (escala.h)

// Quantos nomes de elenco cabem. O web para em oito (:568); aqui o teto e o do
// dado, nao o do layout: CatItem guarda seis.
#define PAUSAO_ELENCO_MAX 6

#ifdef NV_TPK_NUVIO_HOME
// 05.2 — o painel de pausa OFICIAL da 1.4.9, variante tizen-tv. Fontes:
//   css/components-31.css:424-437  (camada de tela cheia, opacidade)
//   css/components-32.css:1-170    (veu de 3 camadas, relogio, ficha)
//   css/components-32.css:271-415  (overrides .tizen-tv, os que a TV usa)
//   playerScreenMethods-20-sync-native-paused-state-for-pause-overlay.js:160-207
//     (a ordem e o conteudo do markup)
//   playerScreenHelpers-02-language-code-aliases.js:445-447
//     (PAUSE_OVERLAY_DELAY_MS 5000, MAX_PAUSE_OVERLAY_CAST 8)
// O corpo de vidro logo abaixo continua sendo o caminho Legacy, byte a byte.
#define NV_NUVIO_PAUSA_MARGEM     112.0f   // left/right do conteudo (era 96)
#define NV_NUVIO_PAUSA_BASE       240.0f   // margem inferior da ficha (era 150)
#define NV_NUVIO_PAUSA_CLOCK_TOPO  80.0f   // topo do relogio
#define NV_NUVIO_PAUSA_CLOCK_PX    68.0f   // 68px / 64px, peso 400
#define NV_NUVIO_PAUSA_CLOCK_LD    64.0f
#define NV_NUVIO_PAUSA_KICK_LD     48.0f   // 32px / 48px
#define NV_NUVIO_PAUSA_LOGO_H     192.0f   // .player-pause-logo (altura)
#define NV_NUVIO_PAUSA_LOGO_CARGO 960.0f   // largura de carga do logo
#define NV_NUVIO_PAUSA_TIT_VAO     24.0f   // logo/titulo, margin-top 24
#define NV_NUVIO_PAUSA_TIT_LD      72.0f   // 56px / 72px, 2 linhas
#define NV_NUVIO_PAUSA_META_VAO    16.0f   // .player-pause-meta-line
#define NV_NUVIO_PAUSA_META_LD     48.0f   // 32px / 48px
#define NV_NUVIO_PAUSA_EP_VAO      24.0f   // .player-pause-episode-title
#define NV_NUVIO_PAUSA_EP_LD       56.0f   // 40px / 56px, 2 linhas
#define NV_NUVIO_PAUSA_SIN_VAO     32.0f   // .player-pause-description
#define NV_NUVIO_PAUSA_SIN_LD      48.0f   // 32px / 48px, 3 linhas
#define NV_NUVIO_PAUSA_CAST_VAO    40.0f   // .player-pause-cast-section
#define NV_NUVIO_PAUSA_CAST_ROT_LD 40.0f   // rotulo 28px / 40px
#define NV_NUVIO_PAUSA_CHIP_VAO    24.0f   // fileira, margin-top 24
#define NV_NUVIO_PAUSA_CHIP_H      80.0f   // 20 + 40 + 20 do chip
#define NV_NUVIO_PAUSA_CHIP_RAIO   24.0f   // raio do chip, em px de layout
#define NV_NUVIO_PAUSA_CHIP_PAD_X  36.0f   // padding horizontal do chip
#define NV_NUVIO_PAUSA_CHIP_OLHO   28.0f   // chip a chip (gap 14dp)
// O painel oficial mostra ate oito nomes de direcao, roteiro e elenco.
#define NV_NUVIO_PAUSA_CAST_MAX    8

static void pausaoNome(char nomes[][128], int *n, const char *inicio, size_t tam) {
  while (tam && isspace((unsigned char)*inicio)) { ++inicio; --tam; }
  while (tam && isspace((unsigned char)inicio[tam - 1])) --tam;
  if (!tam || tam >= sizeof nomes[0] || *n >= NV_NUVIO_PAUSA_CAST_MAX) return;
  for (int i = 0; i < *n; ++i) {
    if (strlen(nomes[i]) == tam && !strncasecmp(nomes[i], inicio, tam)) return;
  }
  memcpy(nomes[*n], inicio, tam);
  nomes[*n][tam] = 0;
  ++*n;
}

// CatItem guarda os nomes da equipe em linhas separadas por ", ".
// Os chips mostram so o nome, mesmo quando a pessoa tem mais de um credito.
static void pausaoEquipe(char nomes[][128], int *n, const char *inicio) {
  while (*inicio && *n < NV_NUVIO_PAUSA_CAST_MAX) {
    const char *fim = strstr(inicio, ", ");
    pausaoNome(nomes, n, inicio, fim ? (size_t)(fim - inicio) : strlen(inicio));
    if (!fim) break;
    inicio = fim + 2;
  }
}

static int pausaoElenco(const CatItem *c, char nomes[][128]) {
  int n = 0;
  pausaoEquipe(nomes, &n, c->direcao);
  pausaoEquipe(nomes, &n, c->escrita);
  for (int i = 0; i < c->nElenco && i < CAT_ELENCO_MAX && n < NV_NUVIO_PAUSA_CAST_MAX; ++i)
    pausaoNome(nomes, &n, c->elenco[i].nome, strlen(c->elenco[i].nome));
  return n;
}

// Os quatro stops CSS (0.6/0.4/0.2/0 em 0/30/60/100%). Cada trecho usa o
// shader suave de GFX_VEU_CSS. O chapado no fim de cada trecho e a rampa
// transparente sobre ele: os extremos coincidem, sem as emendas visiveis das
// oito faixas de cor constante.
static void nuvioPausaTrecho(float y, float h, float topo, float fim, float a) {
  GfxRect r = { 0.0f, y, NV_TELA_W, h };
  float rampa;
  gfx_cor(r, 0, 0.0f, 0.0f, 0.0f, fim * a);
  rampa = (topo - fim) / (1.0f - fim);
  if (rampa > 0.0f) gfx_veu_css(r, 1, 0.0f, 1.0f, rampa * a);
}

static float nuvioPausaAlturaLinha(TxtLinha l, float alturaCss) {
  return l.h > alturaCss ? l.h : alturaCss;
}

static void nuvioPausaHora(char *saida, size_t n) {
#ifdef NV_SHOT_HOOKS
  const char *fixa = getenv("NUVIO_SHOT_CLOCK");
  if (fixa && strlen(fixa) == 5 && fixa[2] == ':') {
    snprintf(saida, n, "%s", fixa);
    return;
  }
#endif
  hora_tela_t(saida, n, time(NULL));
}

// A meta do web separa codigo e nome: [ano, S1E2] na linha de meta e o nome do
// episodio na linha de baixo. A linha que o player monta ("T1E2 · Nome") ja
// tem os dois; cortar no primeiro separador.
static void nuvioPausaEp(const char *linha, char *codigo, size_t nc,
                         char *nome, size_t nn) {
  const char *sep;
  codigo[0] = nome[0] = 0;
  if (!linha || !linha[0]) return;
  sep = strstr(linha, " \xc2\xb7 ");
  if (!sep) { snprintf(codigo, nc, "%s", linha); return; }
  snprintf(codigo, nc, "%.*s", (int)(sep - linha), linha);
  snprintf(nome, nn, "%s", sep + 4);
}
#endif

static int    visivel;
static float  anim;            // 0..1, a entrada por mola
static Uint32 desdeQuando;     // quando a condicao passou a valer; 0 = nao vale
static int    idxItem = -1;
static char   idItem[64];      // o titulo de idxItem (#190; ver pausao.h)
static char   epLinha[220];

// See pausao.h. Clearing `desdeQuando` makes pausao_atualizar re-arm from NOW
// on the next frame, which is exactly what the web's schedulePauseOverlay() does.
void pausao_activity(void) {
  desdeQuando = 0;
}

void pausao_fechar(void) {
  visivel = 0;
  anim = 0.0f;
  desdeQuando = 0;
  idxItem = -1;
  idItem[0] = 0;
  epLinha[0] = 0;
}

int pausao_indice(void) { return cat_indice_vivo(idxItem, idItem); }

void pausao_atualizar(float dt, Uint32 agora, int podeSubir, int idx,
                      const char *imdb, const char *linhaEp) {
  idxItem = idx;
  snprintf(idItem, sizeof idItem, "%s", imdb ? imdb : "");
  snprintf(epLinha, sizeof epLinha, "%s", linhaEp ? linhaEp : "");

  // O ajuste e consultado AQUI e nao na abertura: desligar a opcao com o painel
  // de pe tem de derrubar o painel, e nao valer so no filme seguinte.
  if (!podeSubir || !ajustes_pausa_overlay()) {
    // schedulePauseOverlay/syncPauseOverlayState (:7397): condicao que cai
    // derruba o painel e ZERA o relogio. Rearmar de onde parou faria uma
    // sequencia de pausas curtas somar cinco segundos e o painel subir sozinho
    // no meio de uma cena.
    visivel = 0;
    desdeQuando = 0;
  } else {
    if (!desdeQuando) desdeQuando = agora;
    if (!visivel && agora - desdeQuando >= PAUSAO_ESPERA_MS) visivel = 1;
  }

  anim = anim_mola(anim, visivel ? 1.0f : 0.0f, dt,
                   visivel ? NV_MOLA_FOCO : NV_MOLA_DESFOCO);
  if (!visivel && anim < 0.004f) anim = 0.0f;
}

// Enquanto o painel ainda esta saindo ele continua desenhado, mas ja NAO e
// visivel para quem pergunta: se fosse, o player manteria os controles
// recolhidos durante a saida e a barra so voltaria depois do fade.
int pausao_visivel(void) { return visivel; }

int pausao_evento(const SDL_Event *e) {
  SDL_Keycode k;
  if (!visivel || !e || e->type != SDL_KEYDOWN) return PAUSAO_LIVRE;
  k = e->key.keysym.sym;

  // player_evento dismisses this panel on Back before reaching this handler.
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE ||
      k == SDLK_DELETE) return PAUSAO_LIVRE;

  visivel = 0;
  desdeQuando = 0;

  // playerScreen.js:22212 — OK/Play com o painel de pe derruba o painel E
  // retoma. E o gesto obvio: quem esta olhando a ficha e aperta o centro quer
  // voltar ao filme, nao so fechar uma caixa.
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
    return PAUSAO_RETOMAR;

  // Qualquer outra tecla (:22218): derruba o painel e devolve os controles. O
  // relogio dos 5s recomeca sozinho no proximo `pausao_atualizar`, porque
  // `desdeQuando` foi zerado — que e o `schedulePauseOverlay()` do web.
  return PAUSAO_CONSUMIU;
}

// O SELO "Pausado" (pilula de 56 px com o icone). Publico desde 29/09/2026: o
// OSD do canal ao vivo pausado usa este mesmo selo, e nao um parecido.
float pausao_selo(float x, float y, int direita, float a) {
  TxtLinha lp = txt_linha(TXT_PLR_CORPO, "Pausado", 246, 247, 250, 255);
  float d = PAUSAO_SELO_H, pw = d + 18.0f + (float)lp.w + 26.0f;
  GfxRect pil, ic;
  if (direita) x -= pw;
  pil = (GfxRect){ x, y, pw, d };
  ic  = (GfxRect){ x + 8.0f, y + 8.0f, d - 16.0f, d - 16.0f };
  if (ajustes_vidro()) gfx_vidro_painel(pil, 0.5f, 0.55f, a);
  else                 gfx_cor(pil, 0.5f, 1, 1, 1, 0.16f * a);
  gfx_icone(ic, "pause", 0.96f, 0.96f, 0.96f, 0.94f * a);
  txt_desenhar_alpha(lp, x + d + 6.0f, y + (d - (float)lp.h) * 0.5f, a);
  return pw;
}


// Os campos da meta do catalogo com o ponto de 4 px entre eles (21/400 a 66%).
static float metaPontos(const char *meta, float x, float y, float maxW, float a) {
  char m[192];
  char *q = m, *f;
  float x0 = x;
  int prim = 1;
  snprintf(m, sizeof m, "%s", meta);
  while (q && *q) {
    TxtLinha l;
    f = strstr(q, " \xc2\xb7 ");
    if (f) *f = 0;
    if (!*q) { q = f ? f + 4 : NULL; continue; }   // campo vazio: sem ponto solto
    l = txt_linha(TXT_CAPTION2, q, 243, 242, 239, 168);
    if (!prim) {
      gfx_cor((GfxRect){ x + 10.0f, y + l.h * 0.5f - 2.0f, 4.0f, 4.0f }, 0.5f, 0.953f, 0.949f, 0.937f, 0.40f * a);
      x += 24.0f;
    }
    if (x + l.w > x0 + maxW) break;
    txt_desenhar_alpha(l, x, y, a);
    x += l.w; prim = 0;
    q = f ? f + 4 : NULL;
  }
  return (float)txt_linha(TXT_CAPTION2, "Ag", 0, 0, 0, 255).h;
}

// PONTEIRO (#99): a ficha nao tem item focavel (o player para de registrar os
// controles com ela no ar). Um alvo na tela inteira, com focar que nao mexe em
// nada, faz o clique ser o OK de sempre (pausao_evento: derruba a ficha e
// retoma, o gesto do web) mesmo com a pilula da ilha registrando o dela.
static void ponteiroFicha(int a, int b) { (void)a; (void)b; }

static void pausao_desenharCorpo_(Uint32 agora, const PausaoCena *cena);
#ifdef NV_TPK_NUVIO_HOME
// 05.2: o corpo OFICIAL. Tudo aqui tem contraparte direta no CSS citado nas
// constantes de cima; nada volta para o corpo de vidro.
static void pausao_desenharNuvio_(Uint32 agora, const PausaoCena *cena, const CatItem *c, float a) {
  float y, sobe, alt = 0.0f, lw = 0.0f, lh = 0.0f, larg;
  float hKick = 0.0f, hTit = 0.0f, hMeta = 0.0f, hEp = 0.0f, hCast = 0.0f;
  const char *marca;
  GLuint logo = 0;
  char codigo[64], nomeEp[160], ano[32], metaLinha[224];
  TxtLinha lKick, lTit = { 0 }, lMeta, lEp = { 0 };
  char nomes[NV_NUVIO_PAUSA_CAST_MAX][128];
  int temLogo, nNomes = pausaoElenco(c, nomes);
  (void)cena; (void)agora;

  // --- VEU: as tres camadas do official (components-32.css:2-19), de baixo
  // para cima: o vertical de 4 paradas em trechos suaves, o chapado de 0.34 e o
  // horizontal 0.88 -> 0. A ordem importa: cada um compõe por cima do anterior.
  nuvioPausaTrecho(0.0f, NV_TELA_H * 0.30f, 0.60f, 0.40f, a);
  nuvioPausaTrecho(NV_TELA_H * 0.30f, NV_TELA_H * 0.30f, 0.40f, 0.20f, a);
  nuvioPausaTrecho(NV_TELA_H * 0.60f, NV_TELA_H * 0.40f, 0.20f, 0.00f, a);
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, 0, 0, 0, 0.34f * a);
  gfx_veu_css((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 2, 0.0f, 1.0f, 0.88f * a);

  larg = NV_TELA_W - 2.0f * NV_NUVIO_PAUSA_MARGEM;

  // --- RELOGIO no alto a direita (components-32.css:21-36; o relogio do
  // overlay e o relogio de parede do ui tick, methods-32:139-149). Live TV
  // nunca chega aqui (podeSubir tem !ehCanal), como o `!isLivePlayback()`.
  { char relogio[24];
    nuvioPausaHora(relogio, sizeof relogio);
    // components-32.css:21-36 — 68px / 64px, peso 400. TXT_LEG_170 e a unica
    // linha de 68px regular do pacote; a familia e forçada para a da interface
    // (a preferencia de legenda pode ser outra).
    { TxtLinha lr = txt_linha_familia(TXT_LEG_170, relogio, 255, 255, 255, 242,
                                      TXT_FAMILIA_INTER);
      txt_desenhar_alpha(lr, NV_TELA_W - NV_NUVIO_PAUSA_MARGEM - lr.w,
                         NV_NUVIO_PAUSA_CLOCK_TOPO +
                           (NV_NUVIO_PAUSA_CLOCK_LD - lr.h) * 0.5f, a); } }

  // --- FICHA: medida antes, ancorada na base (content: bottom 240) ----------
  marca = artehero_logo_sessao(c);
  logo = marca ? tex_obter_larg_qualquer(marca, (int)NV_NUVIO_PAUSA_LOGO_CARGO) : 0;
  nuvioPausaEp(epLinha, codigo, sizeof codigo, nomeEp, sizeof nomeEp);
  ano[0] = 0;
  if (c->meta[0]) {
    const char *sep = strstr(c->meta, " \xc2\xb7 ");
    snprintf(ano, sizeof ano, "%.*s", sep ? (int)(sep - c->meta) : (int)strlen(c->meta), c->meta);
  }
  metaLinha[0] = 0;
  if (ano[0] && codigo[0]) snprintf(metaLinha, sizeof metaLinha, "%s \xe2\x80\xa2 %s", ano, codigo);
  else if (ano[0] || codigo[0]) snprintf(metaLinha, sizeof metaLinha, "%s", ano[0] ? ano : codigo);

  lKick = txt_linha(TXT_PLR_CORPO, i18n("Você está assistindo"), 128, 128, 128, 255);
  hKick = nuvioPausaAlturaLinha(lKick, NV_NUVIO_PAUSA_KICK_LD);
  alt += hKick;
  temLogo = logo != 0;
  if (temLogo) {
    float ar = tex_aspecto(marca);
    lw = NV_NUVIO_PAUSA_LOGO_CARGO;
    lh = ar > 0.0f ? lw / ar : NV_NUVIO_PAUSA_LOGO_H;
    if (lh > NV_NUVIO_PAUSA_LOGO_H) { lh = NV_NUVIO_PAUSA_LOGO_H; lw = lh * ar; }
    alt += NV_NUVIO_PAUSA_TIT_VAO + lh;
  } else {
    lTit = txt_linha_corta(TXT_TITULO2, c->titulo, 255, 255, 255, 255, larg);
    hTit = nuvioPausaAlturaLinha(lTit, NV_NUVIO_PAUSA_TIT_LD);
    alt += NV_NUVIO_PAUSA_TIT_VAO + hTit;
  }
  if (metaLinha[0]) {
    lMeta = txt_linha(TXT_PLR_CORPO, metaLinha, 179, 179, 179, 255);
    hMeta = nuvioPausaAlturaLinha(lMeta, NV_NUVIO_PAUSA_META_LD);
    alt += NV_NUVIO_PAUSA_META_VAO + hMeta;
  } else lMeta.h = 0.0f;
  if (nomeEp[0]) {
    // 40px/400: official .player-pause-episode-title (components-32.css:98);
    // TXT_LEG_100 e a unica linha de 40px regular, sem o negrito do inspetor.
    lEp = txt_linha_corta_familia(TXT_LEG_100, nomeEp, 255, 255, 255, 255, larg,
                                  TXT_FAMILIA_INTER);
    hEp = nuvioPausaAlturaLinha(lEp, NV_NUVIO_PAUSA_EP_LD);
    alt += NV_NUVIO_PAUSA_EP_VAO + hEp;
  }
  if (c->sinopse[0])
    alt += NV_NUVIO_PAUSA_SIN_VAO +
           sinopse_bloco_corta(TXT_PLR_CORPO, c->sinopse, 0, 0, 0, -1.0f, 0.0f,
                               larg, NV_NUVIO_PAUSA_SIN_LD, 0.0f, 3);
  if (nNomes > 0) {
    TxtLinha lr = txt_linha(TXT_CALLOUT, i18n("Elenco"), 128, 128, 128, 255);
    hCast = nuvioPausaAlturaLinha(lr, NV_NUVIO_PAUSA_CAST_ROT_LD);
    alt += NV_NUVIO_PAUSA_CAST_VAO + hCast + NV_NUVIO_PAUSA_CHIP_VAO + NV_NUVIO_PAUSA_CHIP_H;
  }

  sobe = (1.0f - a) * 24.0f;
  y = NV_TELA_H - NV_NUVIO_PAUSA_BASE - alt + sobe;

  txt_desenhar_alpha(lKick, NV_NUVIO_PAUSA_MARGEM,
                     y + (hKick - lKick.h) * 0.5f, a);
  y += hKick;
  if (temLogo) {
    y += NV_NUVIO_PAUSA_TIT_VAO;
    gfx_rect((GfxRect){ NV_NUVIO_PAUSA_MARGEM, y, lw, lh }, logo,
             tex_marca_escura(marca) ? GFX_MARCA : GFX_TEXTO, 0, 0, 0, 0, .95f, .95f, .97f, a);
    y += lh;
  } else if (lTit.h > 0.0f) {
    y += NV_NUVIO_PAUSA_TIT_VAO;
    txt_desenhar_alpha(lTit, NV_NUVIO_PAUSA_MARGEM,
                       y + (hTit - lTit.h) * 0.5f, a);
    y += hTit;
  }
  if (lMeta.h > 0.0f) {
    y += NV_NUVIO_PAUSA_META_VAO;
    txt_desenhar_alpha(lMeta, NV_NUVIO_PAUSA_MARGEM,
                       y + (hMeta - lMeta.h) * 0.5f, a);
    y += hMeta;
  }
  if (lEp.h > 0.0f) {
    y += NV_NUVIO_PAUSA_EP_VAO;
    txt_desenhar_alpha(lEp, NV_NUVIO_PAUSA_MARGEM,
                       y + (hEp - lEp.h) * 0.5f, a);
    y += hEp;
  }
  if (c->sinopse[0]) {
    y += NV_NUVIO_PAUSA_SIN_VAO;
    y += sinopse_bloco_corta(TXT_PLR_CORPO, c->sinopse, 179, 179, 179, NV_NUVIO_PAUSA_MARGEM, y,
                             larg, NV_NUVIO_PAUSA_SIN_LD, a, 3);
  }
  if (nNomes > 0) {
    float x = NV_NUVIO_PAUSA_MARGEM;
    TxtLinha lr = txt_linha(TXT_CALLOUT, i18n("Elenco"), 128, 128, 128, 255);
    y += NV_NUVIO_PAUSA_CAST_VAO;
    txt_desenhar_alpha(lr, x, y + (hCast - lr.h) * 0.5f, a);
    y += hCast + NV_NUVIO_PAUSA_CHIP_VAO;
    // Chip de texto so, como no web: fundo branco 0.1, raio 24, padding
    // 20x36, 28px/40px, um chip por vez ate a margem (nowrap, overflow
    // hidden; components-32.css:148-166 e :381-399). A foto de rosto e do
    // vidro, que continua no Legacy.
    for (int i = 0; i < nNomes; ++i) {
      TxtLinha ln = txt_linha_corta_familia(TXT_LEG_70, nomes[i],
                                            255, 255, 255, 255,
                                            larg - NV_NUVIO_PAUSA_CHIP_PAD_X,
                                            TXT_FAMILIA_INTER);
      float w = (float)ln.w + 2.0f * NV_NUVIO_PAUSA_CHIP_PAD_X;
      if (x + w > NV_TELA_W - NV_NUVIO_PAUSA_MARGEM) break;
      gfx_cor((GfxRect){ x, y, w, NV_NUVIO_PAUSA_CHIP_H }, NV_NUVIO_PAUSA_CHIP_RAIO / NV_NUVIO_PAUSA_CHIP_H,
              1, 1, 1, 0.10f * a);
      txt_desenhar_alpha(ln, x + NV_NUVIO_PAUSA_CHIP_PAD_X,
                         y + (NV_NUVIO_PAUSA_CHIP_H - (float)ln.h) * 0.5f, a);
      x += w + NV_NUVIO_PAUSA_CHIP_OLHO;
    }
  }
}
#endif
// Camada ampliada (escala.h): o corpo desenha na tela virtual.
void pausao_desenhar(Uint32 agora, const PausaoCena *cena) {
  ESCALA_INI();
  pausao_desenharCorpo_(agora, cena);
  ESCALA_FIM();
}
static void pausao_desenharCorpo_(Uint32 agora, const PausaoCena *cena) {
  const CatItem *c;
  float a = anim, y, sobe, alt = 0.0f, hSin = 0.0f, hMeta = 0.0f, lw = 0.0f, lh = 0.0f;
  const char *marca;
  GLuint logo = 0;
  TxtLinha lEp = { 0 };
  int temEp = 0, temCast, i;
  (void)agora;

  if (a <= 0.004f) return;
  if (visivel) ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, ponteiroFicha, NULL, 0, 0);
  // PELO TITULO, e nao so pelo indice (#190): uma troca de bloco entre o
  // pausao_atualizar e este desenho poe outro titulo na mesma posicao.
  { int i = cat_indice_vivo(idxItem, idItem);
    if (i < 0) return;
    idxItem = i; }
  c = cat_item(idxItem);
  if (!c) return;

#ifdef NV_TPK_NUVIO_HOME
  // 05.2: a ficha oficial. O corpo de vidro abaixo nao roda com a flag.
  pausao_desenharNuvio_(agora, cena, c, a);
  return;
#endif

  // --- VEUS: o degrade da esquerda (.78 -> 0 a 80%) e o leve de baixo, pelo
  // shader com dither. A arte continua viva a direita.
  gfx_veu_css((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 2, 0.0f, 0.80f, 0.78f * a);
  gfx_veu_css((GfxRect){ 0, NV_TELA_H - 300.0f, NV_TELA_W, 300.0f }, 0, 1.0f, 1.0f, 0.60f * a);

  // --- A PILULA DA ILHA diz "Pausado" (hora e "termina as" vem do player) ----
  { PlrIlhaPedido p;
    memset(&p, 0, sizeof p);
    p.icone = "pl_pause-f"; p.texto = i18n("Pausado");
    plrilha_pedir(&p); }

  // --- FICHA: medida antes, ancorada na base -----------------------------------
  marca = artehero_logo_sessao(c);
  logo = marca ? tex_obter_larg_qualquer(marca, 420) : 0;
  if (logo) {
    float ar = tex_aspecto(marca);
    lw = 420.0f; lh = ar > 0.0f ? lw / ar : 120.0f;
    if (lh > 120.0f) { lh = 120.0f; lw = lh * ar; }
  } else lh = (float)txt_linha_corta(TXT_TITULO2, c->titulo, 255, 255, 255, 255, PAUSAO_LARG).h;
  alt = 18.0f + 18.0f + lh;                         // kicker + vao + logo
  if (epLinha[0]) {
    lEp = txt_linha_corta(TXT_G30B, epLinha, 243, 242, 239, 255, PAUSAO_LARG);
    temEp = 1;
    alt += 20.0f + (float)lEp.h;
  }
  if (c->meta[0]) { hMeta = 25.0f; alt += 12.0f + hMeta; }
  if (c->sinopse[0]) {
    hSin = sinopse_bloco_corta(TXT_DET_META2, c->sinopse, 0, 0, 0, -1.0f, 0.0f,
                           PAUSAO_LARG, PAUSAO_LD_SIN, 0.0f, PAUSAO_SIN_LINHAS);
    alt += 16.0f + hSin;
  }
  temCast = c->nElenco > 0;
  if (temCast) alt += 28.0f + 18.0f + 14.0f + PAUSAO_CHIP_H;

  // Sobe 24px entrando. E o unico movimento do painel.
  sobe = (1.0f - a) * 24.0f;
  y = NV_TELA_H - PAUSAO_BASE - alt + sobe;

  plrui_kicker("Você está assistindo", PAUSAO_X, y, 243, 242, 239, a * 0.62f);
  y += 18.0f + 18.0f;
  if (logo) {
    gfx_rect((GfxRect){ PAUSAO_X, y, lw, lh }, logo,
             tex_marca_escura(marca) ? GFX_MARCA : GFX_TEXTO, 0, 0, 0, 0, .95f, .95f, .97f, a);
  } else txt_desenhar_alpha(txt_linha_corta(TXT_TITULO2, c->titulo, 255, 255, 255, 255, PAUSAO_LARG), PAUSAO_X, y, a);
  y += lh;
  if (temEp) { y += 20.0f; txt_desenhar_alpha(lEp, PAUSAO_X, y, a); y += lEp.h; }
  if (hMeta > 0.0f) { y += 12.0f; metaPontos(c->meta, PAUSAO_X, y, PAUSAO_LARG, a); y += hMeta; }
  if (hSin > 0.0f) {
    y += 16.0f;
    sinopse_bloco_corta(TXT_DET_META2, c->sinopse, 243, 242, 239, PAUSAO_X, y, PAUSAO_LARG,
                    PAUSAO_LD_SIN, a * 0.78f, PAUSAO_SIN_LINHAS);
    y += hSin;
  }

  // ELENCO com rosto: pilulas no material da ilha, a foto em disco de 44.
  if (temCast) {
    float x = PAUSAO_X;
    y += 28.0f;
    plrui_kicker("Elenco", PAUSAO_X, y, 243, 242, 239, a * 0.45f);
    y += 18.0f + 14.0f;
    for (i = 0; i < c->nElenco && i < PAUSAO_ELENCO_MAX; i++) {
      TxtLinha l = txt_linha(TXT_G19M, c->elenco[i].nome, 243, 242, 239, 255);
      const char *foto = c->elenco[i].foto;
      GLuint tf = foto[0] ? tex_obter_larg(foto, 88.0f) : 0;
      float w = 6.0f + 44.0f + 12.0f + (float)l.w + 22.0f;
      GfxRect chip = { x, y, w, PAUSAO_CHIP_H }, ro = { x + 6.0f, y + 6.0f, 44.0f, 44.0f };
      if (x + w > NV_TELA_W - PAUSAO_X) break;   // uma fileira so
      plrui_material(chip, 28.0f, 0, a);
      if (tf) {
        gfx_tex_aspect_atual = tex_aspecto(foto);
        gfx_rect(ro, tf, GFX_CARD, 0, 0, 0, 0.5f, 0, 0, 0, a);
        gfx_tex_aspect_atual = 0.0f;
      } else gfx_cor(ro, 0.5f, NV_COR_ESQUELETO_R, NV_COR_ESQUELETO_G, NV_COR_ESQUELETO_B, a);
      txt_desenhar_alpha(l, x + 6.0f + 44.0f + 12.0f, y + (PAUSAO_CHIP_H - (float)l.h) * 0.5f, a);
      x += w + 12.0f;
    }
  }

  // --- BARRA: a MESMA do OSD, com o tempo acima dela a direita -----------------
  if (cena && cena->dur > 0.0f) {
    char t1[24], t2[32], d[24];
    plrui_tempo(t1, sizeof t1, cena->pos);
    plrui_tempo(d, sizeof d, cena->dur);
    snprintf(t2, sizeof t2, "/ %s", d);
    plrui_barra(PAUSAO_X, PAUSAO_BARRA_Y, NV_TELA_W - 2.0f * PAUSAO_X, cena->pos / cena->dur, 0.0f, 0, NULL, 0, a);
    { TxtLinha l2 = txt_linha(TXT_ILHA_NOME, t2, 243, 242, 239, 128);
      TxtLinha l1 = txt_linha(TXT_ILHA_NOME, t1, 243, 242, 239, 235);
      float xr = NV_TELA_W - PAUSAO_X - l2.w;
      float timeY = telefoneui_ativo() ? PAUSAO_BARRA_Y - 52.0f : 938.0f;
      txt_desenhar_alpha(l2, xr, timeY, a);
      txt_desenhar_alpha(l1, xr - 8.0f - l1.w, timeY, a); }
  }
}
