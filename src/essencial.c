// TELA DE SETUP INICIAL DE ADDONS DO ESSENTIAL (checkpoint 13) — o equivalente
// nativo de js/ui/screens/onboarding/essentialAddonSetupScreen.js. Modulo
// proprio e fechado: estado, copia official, a mesma casca visual da tela de
// escolha (.experience-mode-screen, components-55.css:110-190 — o modificador
// .essential-addon-setup nao acrescenta CSS nenhuma) e as teclas Left/Right/
// Enter oficiais (onKeyDown, essentialAddonSetupScreen.js:57-66). O
// finish(skipped) nao roda aqui: `escolhido`/`escolhaVal` congelam a tela e o
// app.c grava o desprezo pela porta da experiencia e roteia os dois destinos.
//
// MEDIDAS: as da etapa MODO da tela de escolha (experiencia.c), porque o grid
// .experience-mode-options sem .is-layout e o mesmo — 2 cartoes de 28rem — e o
// rem e o --tv-body-text de base.css (clamp(18px, 1.18vw, 24px)): 1.18vw a
// 1920 = 22.656px.
#ifdef NV_TPK_NUVIO_HOME
#include "essencial.h"
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "ajustes.h"
#include "logoapp.h"
#include "tex_cache.h"

#include <stddef.h>

// --- COPIA OFFICIAL -----------------------------------------------------------
// Os fallbacks em ingles do proprio arquivo official
// (essentialAddonSetupScreen.js:31-35; nenhuma destas chaves tem entrada em
// idioma_tab.h; mesma regra do CLONE-01: nao traduzir por conta). O cartao de
// continuar usa a MESMA chave essential_addon_setup_subtitle do paragrafo,
// porem com fallback proprio (:35) — e o fallback que manda no nativo.
#define ESS_TXT_TITULO    "Set up your add-ons"
#define ESS_TXT_SUB       "Add a manifest URL manually now, or skip and configure add-ons later from Settings."
#define ESS_TXT_CARTA0    "Manage from phone"
#define ESS_TXT_SUB0      "Scan a QR code to install or remove add-ons from your phone"
#define ESS_TXT_CARTA1    "Continue for now"
#define ESS_TXT_SUB1      "You can add them later from Settings."

// --- MEDIDAS (components-55.css:110-190 + base.css, a 1920x1080) ---------------
#define ESS_REM           22.656f  // --tv-body-text: clamp(18px, 1.18vw, 24px)
#define ESS_VH            10.8f
#define ESS_LOGO_W        360.0f   // .experience-mode-logo: min(22vw, 360px) -> 360
#define ESS_LOGO_ASP      3.15f    // wordmark oficial 1085x344; o nativo (nuvio_wordmark.png 800x254) e o mesmo corte
#define ESS_LOGO_H        (ESS_LOGO_W / ESS_LOGO_ASP)          // 114.29
#define ESS_LOGO_VAO      (4.0f * ESS_VH)                      // margin-bottom 4vh = 43.2
#define ESS_H1_VAO        ESS_REM                              // h1 margin-bottom 1rem
#define ESS_OPCOES_TOPO   (3.0f * ESS_REM)                     // .experience-mode-options margin-top 3rem
#define ESS_VAO           (1.4f * ESS_REM)                     // gap 1.4rem = 31.72
#define ESS_PAD           (1.5f * ESS_REM)                     // padding do cartao 1.5rem = 33.98
#define ESS_STRONG_VAO    (0.55f * ESS_REM)                    // strong margin-bottom 0.55rem = 12.46
#define ESS_RAIO          ESS_REM                              // border-radius 1rem = 22.66
#define ESS_FOCO_ESCALA   1.025f   // .experience-mode-card.focused transform
// Largura de cartao: o grid minmax() resolve nos MAXIMOS (a tela cabe):
// 28rem em 2 colunas, como a etapa modo da tela de escolha.
#define ESS_CARTA_W       (28.0f * ESS_REM)   // 634.4
// strong/linhas do span em altura de CSS (line-height normal 1.2; span 1.45).
// O span entra SEMPRE em 2 linhas na largura oficial (o do continuar e curto,
// mas a linha do vizinho dita a altura da fileira) — o desenho corta em 2
// (txt_bloco_corta) para a fonte mais larga da Inter nao abrir o cartao.
#define ESS_STRONG_H      (30.59f * 1.2f)    // 1.35rem = 30.59
#define ESS_SPAN_LINHA    (ESS_REM * 1.45f)  // 32.85
#define ESS_SPAN_LINHAS   2
#define ESS_CARTA_H       (ESS_PAD + ESS_STRONG_H + ESS_STRONG_VAO \
                           + ESS_SPAN_LINHAS * ESS_SPAN_LINHA + ESS_PAD)

// --- ESTADO --------------------------------------------------------------------
static int aberto;      // a tela esta em cena (mount/cleanup oficiais)
static int foco;        // data-index do cartao focado
static int escolhido;   // o OK de um cartao fechou a tela (finish oficial)
static int escolhaVal;  // ESS_ESCOLHA_* da escolha fechada

void essencial_iniciar(void) {
  aberto = 1;
  foco = 0;                    // ScreenUtils.setInitialFocus: primeiro cartao
  escolhido = 0;
  escolhaVal = ESS_ESCOLHA_ADDONS;
}

int essencial_foco(void)      { return foco; }
int essencial_escolhido(void) { return escolhido; }
int essencial_escolha(void)   { return escolhaVal; }

// --- COPIA ---------------------------------------------------------------------
const char *essencial_titulo(void)    { return ESS_TXT_TITULO; }
const char *essencial_subtitulo(void) { return ESS_TXT_SUB; }

const char *essencial_cartao_nome(int i) {
  if (i < 0 || i > 1) return NULL;
  return i == 0 ? ESS_TXT_CARTA0 : ESS_TXT_CARTA1;
}

const char *essencial_cartao_sub(int i) {
  if (i < 0 || i > 1) return NULL;
  return i == 0 ? ESS_TXT_SUB0 : ESS_TXT_SUB1;
}

// --- GEOMETRIA -----------------------------------------------------------------
// O mesmo empilhamento centrado da tela de escolha: os cartoes saem das linhas
// de texto medidas no desenho — a fonte embarcada nao bate com o line-height
// do CSS.
static float essCartasX0(void) {
  return (NV_TELA_W - (2.0f * ESS_CARTA_W + ESS_VAO)) * 0.5f;
}

// --- TECLAS --------------------------------------------------------------------
// onKeyDown official (essentialAddonSetupScreen.js:57-66): 37/39 movem o foco
// um cartao (ScreenUtils.moveFocus: indice + direcao, SEM volta na borda —
// screen.js:97-100), 13 clica o focado. Back e da FocusEngine e nao passa por
// aqui. `escolhido` congela a tela: o app e que grava e sai.
void essencial_evento(const SDL_Event *e) {
  SDL_Keycode k;
  if (!aberto || escolhido) return;
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    int dir = k == SDLK_LEFT ? -1 : 1;
    if (foco + dir >= 0 && foco + dir <= 1) foco += dir;
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    escolhido = 1;
    escolhaVal = foco == 0 ? ESS_ESCOLHA_ADDONS : ESS_ESCOLHA_PULAR;
  }
}

// --- DESENHO -------------------------------------------------------------------
// .experience-mode-screen: coluna centrada sobre #090909 com a luz radial do
// acento no topo (radial-gradient circle at 50% 0%, accent 0.12 -> transparent
// 45%). O alcance do CSS e 45% do raio ate o canto mais longe
// (sqrt(960^2 + 1080^2) = 1445) = 650.3px.
static void essFundo(void) {
  float ar, ag, ab;
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
          9.0f / 255.0f, 9.0f / 255.0f, 9.0f / 255.0f, 1.0f);
  ajustes_acento(&ar, &ag, &ab);
  gfx_luz_canto((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
                NV_TELA_W * 0.5f, 0.0f, 650.3f, ar, ag, ab, 0.12f);
}

// O wordmark da marca: o app oficial pinta a imagem da marca (360px de largura
// na pratica); daqui e o logo EM VIGOR na forma horizontal (simbolo + nome),
// cabendo na caixa official 360x114.3 centrada.
static int essLogo(GfxRect caixa, float a) {
  const char *c = logoapp_caminho(logoapp_atual(), LOGO_F_HORIZONTAL);
  GLuint t;
  float asp, w, h;
  if (!c || !c[0]) return 0;
  t = tex_obter_larg(c, caixa.w);
  if (!t) return 0;
  asp = tex_aspecto(c);
  if (asp <= 0.0f) asp = ESS_LOGO_ASP;
  w = caixa.w; h = w / asp;
  if (h > caixa.h) { h = caixa.h; w = h * asp; }
  gfx_tex_aspect_atual = 0.0f;
  gfx_rect((GfxRect){ caixa.x + (caixa.w - w) * 0.5f, caixa.y + (caixa.h - h) * 0.5f, w, h },
           t, GFX_TEXTO, 0, 0, 0, 0.0f, 1, 1, 1, a);
  return 1;
}

void essencial_desenhar(Uint32 agora) {
  (void)agora;
  if (!aberto) return;
  essFundo();

  { // A PILHA CENTRADA, com alturas MEDIDAS das linhas de texto (a fonte
    // embarcada nao bate com o line-height do CSS; a pilha inteira re-centra).
    TxtLinha h1 = txt_linha(TXT_TITULO1, essencial_titulo(), 255, 255, 255, 255);
    TxtLinha sub = txt_linha(TXT_DET_SIN, essencial_subtitulo(), 170, 170, 170, 255);
    float total = ESS_LOGO_H + ESS_LOGO_VAO + (float)h1.h + ESS_H1_VAO
                + (float)sub.h + ESS_OPCOES_TOPO + ESS_CARTA_H;
    float topo = (NV_TELA_H - total) * 0.5f;
    float y;
    int i;
    if (topo < ESS_VH * 7.0f) topo = ESS_VH * 7.0f;   // padding 7vh do CSS
    y = topo;

    essLogo((GfxRect){ (NV_TELA_W - ESS_LOGO_W) * 0.5f, y, ESS_LOGO_W, ESS_LOGO_H }, 1.0f);
    y += ESS_LOGO_H + ESS_LOGO_VAO;
    txt_desenhar_alpha(h1, (NV_TELA_W - h1.w) * 0.5f, y, 1.0f);
    y += (float)h1.h + ESS_H1_VAO;
    txt_desenhar_alpha(sub, (NV_TELA_W - sub.w) * 0.5f, y, 1.0f);
    y += (float)sub.h + ESS_OPCOES_TOPO;

    for (i = 0; i < 2; i++) {
      GfxRect b = { essCartasX0() + (float)i * (ESS_CARTA_W + ESS_VAO), y,
                    ESS_CARTA_W, ESS_CARTA_H };
      int f = i == foco;
      float raio = ESS_RAIO / b.h;
      if (f) {   // .focused: scale(1.025), borda do acento, fundo 0.12
        b.w *= ESS_FOCO_ESCALA; b.h *= ESS_FOCO_ESCALA;
        b.x -= (b.w - ESS_CARTA_W) * 0.5f;
        b.y -= (b.h - ESS_CARTA_H) * 0.5f;
      }
      { float ar, ag, ab;
        gfx_cor(b, raio, 1.0f, 1.0f, 1.0f, (f ? 0.12f : 0.06f) * 1.0f);
        ajustes_acento(&ar, &ag, &ab);
        if (f) gfx_anel(b, raio, 1.0f, ar, ag, ab, 1.0f);
        else   gfx_anel(b, raio, 1.0f, 1.0f, 1.0f, 1.0f, 0.16f); }
      { const char *nome = essencial_cartao_nome(i), *texto = essencial_cartao_sub(i);
        TxtLinha s = txt_linha(TXT_ROW_TITULO, nome, 255, 255, 255, 255);
        txt_desenhar_alpha(s, b.x + ESS_PAD, b.y + ESS_PAD, 1.0f);
        txt_bloco_corta(TXT_CAPTION, texto, 170, 170, 170,
                        b.x + ESS_PAD,
                        b.y + ESS_PAD + ESS_STRONG_H + ESS_STRONG_VAO,
                        b.w - 2.0f * ESS_PAD, ESS_SPAN_LINHA, 1.0f,
                        ESS_SPAN_LINHAS); }
    }
  }
}
#endif
