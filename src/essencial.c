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
#include "experiencia.h"   // a quebra de texto e as medidas das cartas gemeas
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "ajustes.h"
#include "logoapp.h"
#include "tex_cache.h"

#include <stddef.h>

// --- COPIA OFFICIAL -----------------------------------------------------------
// Os valores em ingles RENDERIZADOS pelo oficial: as chaves de
// essentialAddonSetupScreen.js:31-35 resolvem para res/values/strings.xml
// (1362-1363, 1381, 1383), nao para os fallbacks do JS — a captura oficial
// 09-13-28 mostra "Set up add-ons" e o subtitulo do strings.xml. O cartao
// de continuar usa a MESMA chave essential_addon_setup_subtitle do
// paragrafo, entao o span dele repete o subtitulo inteiro.
#define ESS_TXT_TITULO    "Set up add-ons"
#define ESS_TXT_SUB       "Install one add-on to start streaming. You can add more later from Addons."
#define ESS_TXT_CARTA0    "Manage from phone"
#define ESS_TXT_SUB0      "Scan a QR code to install or remove add-ons from your phone"
#define ESS_TXT_CARTA1    "Continue for now"
#define ESS_TXT_SUB1      "Install one add-on to start streaming. You can add more later from Addons."

// --- MEDIDAS (components-55.css:110-190 + base.css, a 1920x1080) ---------------
#define ESS_REM           22.656f  // --tv-body-text: clamp(18px, 1.18vw, 24px)
#define ESS_VH            10.8f
#define ESS_LOGO_W        360.0f   // .experience-mode-logo: min(22vw, 360px) -> 360
#define ESS_LOGO_ASP      3.15f    // wordmark oficial 1085x344; o nativo (nuvio_wordmark.png 800x254) e o mesmo corte
#define ESS_LOGO_H        (ESS_LOGO_W / ESS_LOGO_ASP)          // 114.29
#define ESS_LOGO_VAO      (4.0f * ESS_VH)                      // margin-bottom 4vh = 43.2
#define ESS_H1_VAO        (2.2f * ESS_REM)                     // h1 margin-bottom 1rem + p margin-top 1.2rem = 49.8
#define ESS_OPCOES_TOPO   (4.2f * ESS_REM)                     // p margin-bottom 1.2rem + .experience-mode-options margin-top 3rem = 95.2
#define ESS_VAO           (1.4f * ESS_REM)                     // gap 1.4rem = 31.72
#define ESS_PAD           (1.5f * ESS_REM)                     // padding do cartao 1.5rem = 33.98
#define ESS_STRONG_VAO    (0.55f * ESS_REM)                    // strong margin-bottom 0.55rem = 12.46
#define ESS_RAIO          ESS_REM                              // border-radius 1rem = 22.66
#define ESS_FOCO_ESCALA   1.025f   // .experience-mode-card.focused transform
// Largura de cartao: o grid minmax() resolve nos MAXIMOS (a tela cabe):
// 28rem em 2 colunas, como a etapa modo da tela de escolha.
#define ESS_CARTA_W       (28.0f * ESS_REM)   // 634.4
// O strong e o mesmo do cartao da tela de escolha: 1.35rem/700 (o
// TXT_G30B, 30/700, e o estilo que bate). A descricao herda a fonte do
// botao no oficial (13,33/400) — TXT_AJ_MINI13 (14/400). Antes ficava em
// TXT_CAPTION (22), quase o dobro do CSS, e por isso o cartao saia ~46px
// mais alto que o da tela de escolha mesmo com a mesma casca.
#define ESS_STRONG_FONTE  TXT_G30B
#define ESS_STRONG_H      (35.0f)            // caixa de linha do 1.35rem/700 no CSS
#define ESS_SPAN_FONTE    TXT_AJ_MINI13
#define ESS_SPAN_LINHA    (14.0f * 1.45f)    // 20.3
#define ESS_SPAN_MAX      4                  // teto de linhas (idioma longo)
// Altura das duas cartas: a mesma base do cartao de modo da tela de escolha
// (padding x2 + strong + margem + bordas), mais as linhas que a descricao
// mais longa pedir. O CSS deixa a fileira toda com a altura da maior.
#define ESS_CARTA_BASE    (2.0f * ESS_PAD + ESS_STRONG_H + ESS_STRONG_VAO + 2.0f)
// Titulo e subtitulo: a mesma pilha centralizada e a mesma quebra da tela de
// escolha (padding 8vw do CSS; p com max-width 54rem), para a copia de um
// idioma longo refluir em vez de sair da tela.
// Mesmos corpos da tela de escolha, medidos na captura oficial
// 11-experience.png: h1 68/700, subtitulo 27/400 (TXT_EXP_*).
#define ESS_H1_FONTE      TXT_EXP_H1
#define ESS_H1_W          (NV_TELA_BASE_W - 2.0f * 0.08f * NV_TELA_BASE_W)  // 1612.8
#define ESS_SUB_FONTE     TXT_EXP_SUB
#define ESS_SUB_W         (54.0f * ESS_REM)                                // 1223.4
#define ESS_H1_LINHA      (ESS_REM * 3.45f)   // 3rem a 1,15 de entrelinha = 78,2
#define ESS_SUB_LINHA     (ESS_REM * 1.64f)   // 1,2rem a 1,36 = 37,2
#define ESS_H1_MAX        3
#define ESS_SUB_MAX       4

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

// Linhas da descricao mais longa, na largura util das cartas. As duas cartas
// ficam com a altura da maior, como o grid do CSS (align-items: stretch).
static int essDescricaoLinhas(void) {
  float largura = ESS_CARTA_W - 2.0f * ESS_PAD;
  int na = experiencia_texto_linhas(ESS_SPAN_FONTE, essencial_cartao_sub(0),
                                    largura, ESS_SPAN_MAX);
  int nb = experiencia_texto_linhas(ESS_SPAN_FONTE, essencial_cartao_sub(1),
                                    largura, ESS_SPAN_MAX);
  return na > nb ? na : nb;
}

static float essCartaH(void) {
  return ESS_CARTA_BASE + (float)essDescricaoLinhas() * ESS_SPAN_LINHA;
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
// .experience-mode-screen (a tela usa essa classe: essentialAddonSetupScreen
// linha 26): coluna centrada sobre #090909 com a luz radial no topo
// (radial-gradient circle at 50% 0%, rgba(var(--accent-rgb,255,255,255),.12)
// -> transparent 45%; components-55.css:110-123). A variavel nunca e definida:
// o fallback branco vale sempre, nao o acento do tema. A queda e LINEAR
// (interpolacao dos stops), dai o GFX_LUZ_CSS — mesma conta da tela de
// experiencia (11). O alcance do CSS e 45% do raio ate o canto mais longe
// (sqrt(960^2 + 1080^2) = 1445) = 650.3px.
static void essFundo(void) {
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
          9.0f / 255.0f, 9.0f / 255.0f, 9.0f / 255.0f, 1.0f);
  gfx_luz_canto_css((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
                    NV_TELA_W * 0.5f, 0.0f, 650.3f, 1.0f, 1.0f, 1.0f, 0.12f);
}

// O wordmark da marca: o app oficial pinta a imagem da marca (360px de largura
// na pratica); daqui e o logo CLASSICO na forma horizontal (simbolo + nome),
// cabendo na caixa official 360x114.3 centrada. O logoapp_atual() seguia a
// preferencia de "Logo do app" e podia pintar "NUVIO LEGACY" aqui, enquanto o
// oficial nesta tela e sempre a marca Nuvio.
static int essLogo(GfxRect caixa, float a) {
  const char *c = logoapp_caminho(LOGO_CLASSICO, LOGO_F_HORIZONTAL);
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
    float h1h = experiencia_texto_altura(ESS_H1_FONTE, essencial_titulo(),
                                         ESS_H1_W, ESS_H1_LINHA, ESS_H1_MAX);
    float subh = experiencia_texto_altura(ESS_SUB_FONTE, essencial_subtitulo(),
                                          ESS_SUB_W, ESS_SUB_LINHA, ESS_SUB_MAX);
    int linhas = essDescricaoLinhas();
    float cartas = essCartaH();
    float total = ESS_LOGO_H + ESS_LOGO_VAO + h1h + ESS_H1_VAO
                + subh + ESS_OPCOES_TOPO + cartas;
    float topo = (NV_TELA_H - total) * 0.5f;
    float y;
    int i;
    if (topo < ESS_VH * 7.0f) topo = ESS_VH * 7.0f;   // padding 7vh do CSS
    y = topo;

    essLogo((GfxRect){ (NV_TELA_W - ESS_LOGO_W) * 0.5f, y, ESS_LOGO_W, ESS_LOGO_H }, 1.0f);
    y += ESS_LOGO_H + ESS_LOGO_VAO;
    experiencia_texto_central(ESS_H1_FONTE, essencial_titulo(), NV_TELA_W * 0.5f,
                              y, ESS_H1_W, ESS_H1_LINHA, ESS_H1_MAX, 255, 255, 255, 1.0f);
    y += h1h + ESS_H1_VAO;
    experiencia_texto_central(ESS_SUB_FONTE, essencial_subtitulo(), NV_TELA_W * 0.5f,
                              y, ESS_SUB_W, ESS_SUB_LINHA, ESS_SUB_MAX, 170, 170, 170, 1.0f);
    y += subh + ESS_OPCOES_TOPO;

    for (i = 0; i < 2; i++) {
      GfxRect b = { essCartasX0() + (float)i * (ESS_CARTA_W + ESS_VAO), y,
                    ESS_CARTA_W, cartas };
      int f = i == foco;
      float raio = ESS_RAIO / b.h;
      if (f) {   // .focused: scale(1.025), borda do acento, fundo 0.12
        b.w *= ESS_FOCO_ESCALA; b.h *= ESS_FOCO_ESCALA;
        b.x -= (b.w - ESS_CARTA_W) * 0.5f;
        b.y -= (b.h - cartas) * 0.5f;
      }
      { float ar, ag, ab;
        gfx_cor(b, raio, 1.0f, 1.0f, 1.0f, (f ? 0.12f : 0.06f) * 1.0f);
        ajustes_acento(&ar, &ag, &ab);
        if (f) gfx_anel(b, raio, 1.0f, ar, ag, ab, 1.0f);
        else   gfx_anel(b, raio, 1.0f, 1.0f, 1.0f, 1.0f, 0.16f); }
      { const char *nome = essencial_cartao_nome(i), *texto = essencial_cartao_sub(i);
        TxtLinha s = txt_linha(ESS_STRONG_FONTE, nome, 255, 255, 255, 255);
        txt_desenhar_alpha(s, b.x + ESS_PAD, b.y + ESS_PAD, 1.0f);
        txt_bloco_corta(ESS_SPAN_FONTE, texto, 170, 170, 170,
                        b.x + ESS_PAD,
                        b.y + ESS_PAD + (float)s.h + ESS_STRONG_VAO,
                        b.w - 2.0f * ESS_PAD, ESS_SPAN_LINHA, 1.0f,
                        linhas); }
    }
  }
}
#endif
