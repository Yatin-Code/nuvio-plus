// TELA DE ESCOLHA DA EXPERIENCIA (checkpoint 11.1) — o equivalente nativo de
// js/ui/screens/onboarding/experienceModeSelectionScreen.js: a pergunta
// "Essential ou Advanced?" e, so no Advanced, a escolha do layout inicial
// (Modern/Grid/Classic). Modulo proprio: nada dele existe fora do Nuvio Home.
//
// SUBETAPA 11.1 — CASCA SO. Estado, copia official, geometria do CSS e as
// teclas Left/Right/Enter oficiais (onKeyDown, experienceModeSelectionScreen.js:106-115).
// Sem rota no app.c e sem gravacao: a subetapa seguinte liga o roteamento de
// primeira execucao (experienceModeRouting.js) e a gravacao por perfil; o OK
// de uma carta final fica marcado em `escolhido`/`escolhaVal` para ela.
//
// MEDIDAS: components-55.css:110-190 resolvido a 1920x1080. O rem daqui e o
// --tv-body-text de base.css (clamp(18px, 1.18vw, 24px)): 1.18vw a 1920 =
// 22.656px, e o html inteiro escala por ele — h1 3rem, gap 1.4rem etc. so
// fazem sentido com esse rem, nao com 16px.
#ifdef NV_TPK_NUVIO_HOME
#include "experiencia.h"
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "ajustes.h"
#include "logoapp.h"
#include "tex_cache.h"
#include "addons.h"
#include "dados.h"

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// --- COPIA OFFICIAL -----------------------------------------------------------
// Os fallbacks em ingles do proprio arquivo official (nenhum destes textos tem
// chave em idioma_tab.h; mesma regra do CLONE-01: nao traduzir por conta).
#define EXP_TXT_TITULO_MODO   "Choose your Nuvio experience"
#define EXP_TXT_SUB_MODO      "Start simple or unlock every customization. You can switch anytime."
#define EXP_TXT_ESSENCIAL     "Essential"
#define EXP_TXT_SUB_ESSENCIAL "Focused setup, add-ons, playback basics, Trakt, and account settings."
#define EXP_TXT_AVANCADO      "Advanced"
#define EXP_TXT_SUB_AVANCADO  "Full settings, layout controls, catalog order, collections, plug-ins, and diagnostics."
#define EXP_TXT_TITULO_LAYOUT "Welcome to Nuvio"
#define EXP_TXT_SUB_LAYOUT    "Choose how Nuvio should look on your TV."

static const char *const EXP_LAYOUTS[3] = { "Modern", "Grid", "Classic" };

// --- MEDIDAS (components-55.css:110-190 + base.css, a 1920x1080) --------------
#define EXP_REM           22.656f  // --tv-body-text: clamp(18px, 1.18vw, 24px)
#define EXP_VH            10.8f
#define EXP_LOGO_W        360.0f   // .experience-mode-logo: min(22vw, 360px) -> 360
#define EXP_LOGO_ASP      3.15f    // wordmark oficial 1085x344; o nativo (nuvio_wordmark.png 800x254) e o mesmo corte
#define EXP_LOGO_H        (EXP_LOGO_W / EXP_LOGO_ASP)          // 114.29
#define EXP_LOGO_VAO      (4.0f * EXP_VH)                      // margin-bottom 4vh = 43.2
#define EXP_H1_VAO        EXP_REM                              // h1 margin-bottom 1rem
#define EXP_OPCOES_TOPO   (3.0f * EXP_REM)                     // .experience-mode-options margin-top 3rem
#define EXP_VAO           (1.4f * EXP_REM)                     // gap 1.4rem = 31.72
#define EXP_PAD           (1.5f * EXP_REM)                     // padding do cartao 1.5rem = 33.98
#define EXP_STRONG_VAO    (0.55f * EXP_REM)                    // strong margin-bottom 0.55rem = 12.46
#define EXP_RAIO          EXP_REM                              // border-radius 1rem = 22.66
#define EXP_FOCO_ESCALA   1.025f   // .experience-mode-card.focused transform
// Largura de cartao: o grid minmax() resolve nos MAXIMOS (a tela cabe):
// modo = 28rem em 2 colunas, layout = 20rem em 3 (is-layout).
#define EXP_CARTA_MODO_W  (28.0f * EXP_REM)   // 634.4
#define EXP_CARTA_LAYOUT_W (20.0f * EXP_REM)  // 453.1
// A descricao herda a fonte menor do botao na referencia. As duas cabem
// em uma linha a 1080p; aumentos da escala de texto podem pedir outra.
#define EXP_STRONG_H      (30.59f * 1.2f)
#define EXP_SPAN_FONTE    TXT_AJ_MINI13
#define EXP_SPAN_LINHA    (14.0f * 1.45f)
#define EXP_CARTA_MODO_BASE (2.0f * EXP_PAD + EXP_STRONG_H + EXP_STRONG_VAO + 2.0f)
#define EXP_CARTA_LAYOUT_H (2.0f * EXP_PAD + EXP_STRONG_H + EXP_STRONG_VAO + 2.0f)

// --- ESTADO -------------------------------------------------------------------
static int aberto;      // a tela esta em cena (mount/cleanup oficiais)
static int etapa;       // EXP_ETAPA_MODO | EXP_ETAPA_LAYOUT
static int foco;        // data-index do cartao focado
static int escolhido;   // o OK de uma carta final fechou a escolha
static int escolhaVal;  // EXP_ESCOLHA_* da escolha fechada

// --- SUBETAPA 11.2: ESTADO DO PERFIL ------------------------------------------
// O par do localStorage por perfil do web (experienceModeStore.js/
// layoutPreferences.js): modo valido, desprezo do setup de addons, layout
// oficial e se ja foi escolhido. O aplicador do blob roda no fio do sync e o
// app le no fio do desenho: uma trava, como a de fonteregra.
static pthread_mutex_t travaPerfil = PTHREAD_MUTEX_INITIALIZER;
static int perfilCarregado;  // o perfil dono do estado em memoria (0: nenhum)
static int modoPerfil;       // EXP_MODO_* (experienceModeStore.js: so 2 validos)
static int addonDesprezado;  // addonSetupSkipped
static int layoutPerfil;     // homeLayout: EXP_ESCOLHA_MODERNO/GRADE/CLASSICO
static int layoutGravado;    // hasChosenLayout (layoutPreferences.js)

static void expNomePerfil(char *dst, size_t tam, int perfil) {
  snprintf(dst, tam, "experiencia-p%d.txt", perfil);
}

// Estado zerado. E o "sem escolha" do web: a rota cai na tela de escolha.
static void expZerarPerfil(void) {
  perfilCarregado = 0;
  modoPerfil = EXP_MODO_NENHUM;
  addonDesprezado = 0;
  layoutPerfil = EXP_ESCOLHA_NENHUMA;
  layoutGravado = 0;
}

void experiencia_perfil_carregar(int perfil) {
  char nome[40], *t;
  int m = EXP_MODO_NENHUM, d = 0, l = EXP_ESCOLHA_NENHUMA, g = 0;
  if (perfil <= 0) {
    pthread_mutex_lock(&travaPerfil);
    expZerarPerfil();
    pthread_mutex_unlock(&travaPerfil);
    return;
  }
  expNomePerfil(nome, sizeof nome, perfil);
  t = dados_ler(nome);
  // Uma linha: "modo %d desprezado %d layout %d gravado %d". Arquivo ausente
  // ou truncado = sem escolha, como o localStorage vazio do web.
  if (t && sscanf(t, "modo %d desprezado %d layout %d gravado %d",
                  &m, &d, &l, &g) == 4) {
    if (m < EXP_MODO_ESSENCIAL || m > EXP_MODO_AVANCADO) m = EXP_MODO_NENHUM;
    if (d != 0 && d != 1) d = 0;
    // layout fora dos tres oficiais (ou gravado sem layout) = sem escolha.
    if (l < EXP_ESCOLHA_MODERNO || l > EXP_ESCOLHA_CLASSICO) { l = EXP_ESCOLHA_NENHUMA; g = 0; }
    if (g != 0 && g != 1) g = 0;
  } else {
    m = EXP_MODO_NENHUM; d = 0; l = EXP_ESCOLHA_NENHUMA; g = 0;
  }
  free(t);
  pthread_mutex_lock(&travaPerfil);
  perfilCarregado = perfil;
  modoPerfil = m;
  addonDesprezado = d;
  layoutPerfil = l;
  layoutGravado = g;
  pthread_mutex_unlock(&travaPerfil);
}

// Grava o estado do perfil. CHAMAR COM A TRAVA.
static int expGravarPerfil(void) {
  char nome[40], linha[80];
  if (perfilCarregado <= 0) return 0;
  expNomePerfil(nome, sizeof nome, perfilCarregado);
  snprintf(linha, sizeof linha, "modo %d desprezado %d layout %d gravado %d",
           modoPerfil, addonDesprezado, layoutPerfil, layoutGravado);
  return dados_gravar(nome, linha);
}

int experiencia_layout_definir_settings(int layout) {
  int antesLayout, antesGravado, ok;
  if (layout < EXP_ESCOLHA_MODERNO || layout > EXP_ESCOLHA_CLASSICO) return 0;
  pthread_mutex_lock(&travaPerfil);
  if (perfilCarregado <= 0) { pthread_mutex_unlock(&travaPerfil); return 0; }
  antesLayout = layoutPerfil; antesGravado = layoutGravado;
  layoutPerfil = layout; layoutGravado = 1;
  if (antesLayout == layoutPerfil && antesGravado == layoutGravado) {
    pthread_mutex_unlock(&travaPerfil); return 1;
  }
  ok = expGravarPerfil();
  if (!ok) { layoutPerfil = antesLayout; layoutGravado = antesGravado; }
  pthread_mutex_unlock(&travaPerfil);
  return ok;
}

int experiencia_modo(void) {
  int v;
  pthread_mutex_lock(&travaPerfil); v = modoPerfil; pthread_mutex_unlock(&travaPerfil);
  return v;
}

int experiencia_addon_desprezado(void) {
  int v;
  pthread_mutex_lock(&travaPerfil); v = addonDesprezado; pthread_mutex_unlock(&travaPerfil);
  return v;
}

int experiencia_layout_oficial(void) {
  int v;
  pthread_mutex_lock(&travaPerfil); v = layoutPerfil; pthread_mutex_unlock(&travaPerfil);
  return v;
}

int experiencia_layout_gravado(void) {
  int v;
  pthread_mutex_lock(&travaPerfil); v = layoutGravado; pthread_mutex_unlock(&travaPerfil);
  return v;
}

int experiencia_conta_aplicar(int modo, int temModo, int desprezado, int temDesprezado,
                              int layout, int temLayout, int gravado, int temGravado) {
  int mudou = 0;
  pthread_mutex_lock(&travaPerfil);
  // Cada chave presente muda so a si mesma (mesma regra do laco das ~40
  // opcoes); valores invalidos sao ignorados, como o normalize do web.
  if (temModo && (modo == EXP_MODO_ESSENCIAL || modo == EXP_MODO_AVANCADO) &&
      modo != modoPerfil) { modoPerfil = modo; mudou++; }
  if (temDesprezado && (desprezado == 0 || desprezado == 1) &&
      desprezado != addonDesprezado) { addonDesprezado = desprezado; mudou++; }
  if (temLayout && layout >= EXP_ESCOLHA_MODERNO && layout <= EXP_ESCOLHA_CLASSICO &&
      layout != layoutPerfil) { layoutPerfil = layout; mudou++; }
  if (temGravado && (gravado == 0 || gravado == 1) && gravado != layoutGravado) {
    layoutGravado = gravado; mudou++;
  }
  if (mudou) expGravarPerfil();
  pthread_mutex_unlock(&travaPerfil);
  return mudou;
}

// chooseMode("ESSENTIAL") (experienceModeSelectionScreen.js:68-70): o layout
// vai para modern com hasChosenLayout=true e o modo para ESSENTIAL.
void experiencia_escolher_essencial(void) {
  pthread_mutex_lock(&travaPerfil);
  layoutPerfil = EXP_ESCOLHA_MODERNO;
  layoutGravado = 1;
  modoPerfil = EXP_MODO_ESSENCIAL;
  expGravarPerfil();
  pthread_mutex_unlock(&travaPerfil);
}

// chooseLayout(layout) (:84-86): o layout escolhido com hasChosenLayout=true e
// o modo para ADVANCED.
void experiencia_escolher_layout(int layout) {
  if (layout < EXP_ESCOLHA_MODERNO || layout > EXP_ESCOLHA_CLASSICO) return;
  pthread_mutex_lock(&travaPerfil);
  layoutPerfil = layout;
  layoutGravado = 1;
  modoPerfil = EXP_MODO_AVANCADO;
  expGravarPerfil();
  pthread_mutex_unlock(&travaPerfil);
}

// experienceModeRouting.js:13-20: o setup so abre sem addon instalado no cache
// E sem URL configurada LIGADA (isAddonEnabled). Entrada desligada nao conta
// como configurada — e o que addons_n() sozinho nao distingue. O lado
// "cachedAddons" do oficial nao tem loja nativa propria (a lista nativa e a
// lista configurada da conta), entao uma lista so de desligados abre o setup;
// registrar como limite, nao adivinhar um cache.
//
// A leitura corre por dentro de addons_lista_travar() (a mesma listaTrava dos
// escritores da conta): addons_n()/addons_ativo() leem nAddon/addon[] sem
// trava propria, e a lista muda sob esse mutex no sync. Secao curta: so o
// scan, sem rede nem alocacao.
static int temAddonLigado(void) {
  int i, n, ligado = 0;
  addons_lista_travar();
  n = addons_n();
  for (i = 0; i < n && !ligado; i++) ligado = addons_ativo(i) ? 1 : 0;
  addons_lista_destravar();
  return ligado;
}

int experiencia_rota(void) {
  int m, d, g;
  pthread_mutex_lock(&travaPerfil);
  m = modoPerfil; d = addonDesprezado; g = layoutGravado;
  pthread_mutex_unlock(&travaPerfil);
  // effectiveMode (experienceModeRouting.js:8): o modo, ou ADVANCED quando so
  // o layout foi escolhido um dia.
  if (m == EXP_MODO_NENHUM && g) m = EXP_MODO_AVANCADO;
  if (m == EXP_MODO_NENHUM) return EXP_ROTA_ESCOLHA;
  // Essential sem desprezo e sem addon configurado LIGADO vai ao setup
  // (:13-20).
  if (m == EXP_MODO_ESSENCIAL && !d && !temAddonLigado()) return EXP_ROTA_ADDONS;
  return EXP_ROTA_HOME;
}

void experiencia_iniciar(void) {
  aberto = 1;
  etapa = EXP_ETAPA_MODO;
  foco = 0;                    // ScreenUtils.setInitialFocus: primeiro cartao
  escolhido = 0;
  escolhaVal = EXP_ESCOLHA_NENHUMA;
}

int experiencia_etapa(void)    { return etapa; }
int experiencia_foco(void)     { return foco; }
int experiencia_escolhido(void){ return escolhido; }
int experiencia_escolha(void)  { return escolhaVal; }

int experiencia_cartoes(void) {
  return etapa == EXP_ETAPA_MODO ? 2 : 3;
}

// --- COPIA --------------------------------------------------------------------
const char *experiencia_titulo(void) {
  return etapa == EXP_ETAPA_LAYOUT ? EXP_TXT_TITULO_LAYOUT : EXP_TXT_TITULO_MODO;
}

const char *experiencia_subtitulo(void) {
  return etapa == EXP_ETAPA_LAYOUT ? EXP_TXT_SUB_LAYOUT : EXP_TXT_SUB_MODO;
}

const char *experiencia_cartao_nome(int i) {
  if (i < 0 || i >= experiencia_cartoes()) return NULL;
  if (etapa == EXP_ETAPA_MODO) return i == 0 ? EXP_TXT_ESSENCIAL : EXP_TXT_AVANCADO;
  return EXP_LAYOUTS[i];
}

const char *experiencia_cartao_sub(int i) {
  if (i < 0 || i >= experiencia_cartoes()) return NULL;
  if (etapa == EXP_ETAPA_LAYOUT) return NULL;   // cartao de layout e so o strong
  return i == 0 ? EXP_TXT_SUB_ESSENCIAL : EXP_TXT_SUB_AVANCADO;
}

// --- GEOMETRIA ----------------------------------------------------------------
static float expCartaW(void) {
  return etapa == EXP_ETAPA_MODO ? EXP_CARTA_MODO_W : EXP_CARTA_LAYOUT_W;
}

static int expDescricaoLinhas(void) {
  float largura = EXP_CARTA_MODO_W - 2.0f * (EXP_PAD + 1.0f);
  return txt_largura(EXP_SPAN_FONTE, EXP_TXT_SUB_ESSENCIAL) > largura ||
         txt_largura(EXP_SPAN_FONTE, EXP_TXT_SUB_AVANCADO) > largura ? 2 : 1;
}

static float expCartaH(void) {
  if (etapa == EXP_ETAPA_LAYOUT) return EXP_CARTA_LAYOUT_H;
  return EXP_CARTA_MODO_BASE + (float)expDescricaoLinhas() * EXP_SPAN_LINHA;
}

static float expCartasX0(void) {
  float n = (float)experiencia_cartoes();
  return (NV_TELA_W - (n * expCartaW() + (n - 1) * EXP_VAO)) * 0.5f;
}

float experiencia_carta_x(int i) { return expCartasX0() + (float)i * (expCartaW() + EXP_VAO); }
float experiencia_carta_w(int i) { (void)i; return expCartaW(); }
float experiencia_carta_h(int i) { (void)i; return expCartaH(); }

// --- TECLAS -------------------------------------------------------------------
// onKeyDown official (experienceModeSelectionScreen.js:106-115): 37/39 movem o
// foco um cartao (ScreenUtils.moveFocus: indice + direcao, SEM volta na borda
// — screen.js:97-100), 13 clica o focado. Back e da FocusEngine e nao passa
// por aqui. `escolhido` congela a tela: o app da subetapa seguinte e que sai.
void experiencia_evento(const SDL_Event *e) {
  SDL_Keycode k;
  if (!aberto || escolhido) return;
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  if (k == SDLK_LEFT || k == SDLK_RIGHT) {
    int n = experiencia_cartoes(), dir = k == SDLK_LEFT ? -1 : 1;
    if (foco + dir >= 0 && foco + dir < n) foco += dir;
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    if (etapa == EXP_ETAPA_MODO && foco == 0) {
      // chooseMode("ESSENTIAL"): a escolha fecha (a gravacao e a subetapa seguinte).
      escolhido = 1;
      escolhaVal = EXP_ESCOLHA_ESSENCIAL;
    } else if (etapa == EXP_ETAPA_MODO) {
      // chooseMode("ADVANCED"): so avanca a etapa, com o foco do primeiro cartao.
      etapa = EXP_ETAPA_LAYOUT;
      foco = 0;
    } else {
      // chooseLayout(layout): a escolha fecha com o id official.
      escolhido = 1;
      escolhaVal = EXP_ESCOLHA_MODERNO + foco;
    }
  }
}

// --- DESENHO ------------------------------------------------------------------
// .experience-mode-screen: coluna centrada sobre #090909 com a luz radial do
// acento no topo (radial-gradient circle at 50% 0%, accent 0.12 -> transparent
// 45%). O alcance do CSS e 45% do raio ate o canto mais longe
// (sqrt(960^2 + 1080^2) = 1445) = 650.3px.
static void expFundo(void) {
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
static int expLogo(GfxRect caixa, float a) {
  const char *c = logoapp_caminho(LOGO_CLASSICO, LOGO_F_HORIZONTAL);
  GLuint t;
  float asp, w, h;
  if (!c || !c[0]) return 0;
  t = tex_obter_larg(c, caixa.w);
  if (!t) return 0;
  asp = tex_aspecto(c);
  if (asp <= 0.0f) asp = EXP_LOGO_ASP;
  w = caixa.w; h = w / asp;
  if (h > caixa.h) { h = caixa.h; w = h * asp; }
  gfx_tex_aspect_atual = 0.0f;
  gfx_rect((GfxRect){ caixa.x + (caixa.w - w) * 0.5f, caixa.y + (caixa.h - h) * 0.5f, w, h },
           t, GFX_TEXTO, 0, 0, 0, 0.0f, 1, 1, 1, a);
  return 1;
}

void experiencia_desenhar(Uint32 agora) {
  (void)agora;
  if (!aberto) return;
  expFundo();

  { // A PILHA CENTRADA, com alturas MEDIDAS das linhas de texto (a fonte
    // embarcada nao bate com o line-height do CSS; a pilha inteira re-centra).
    TxtLinha h1 = txt_linha(TXT_TITULO1, experiencia_titulo(), 255, 255, 255, 255);
    TxtLinha sub = txt_linha(TXT_DET_SIN, experiencia_subtitulo(), 170, 170, 170, 255);
    float cartas = expCartaH();
    float total = EXP_LOGO_H + EXP_LOGO_VAO + (float)h1.h + EXP_H1_VAO
                + (float)sub.h + EXP_OPCOES_TOPO + cartas;
    float topo = (NV_TELA_H - total) * 0.5f;
    float y;
    int n = experiencia_cartoes(), i;
    if (topo < EXP_VH * 7.0f) topo = EXP_VH * 7.0f;   // padding 7vh do CSS
    y = topo;

    expLogo((GfxRect){ (NV_TELA_W - EXP_LOGO_W) * 0.5f, y, EXP_LOGO_W, EXP_LOGO_H }, 1.0f);
    y += EXP_LOGO_H + EXP_LOGO_VAO;
    txt_desenhar_alpha(h1, (NV_TELA_W - h1.w) * 0.5f, y, 1.0f);
    y += (float)h1.h + EXP_H1_VAO;
    txt_desenhar_alpha(sub, (NV_TELA_W - sub.w) * 0.5f, y, 1.0f);
    y += (float)sub.h + EXP_OPCOES_TOPO;

    for (i = 0; i < n; i++) {
      GfxRect b = { experiencia_carta_x(i), y, experiencia_carta_w(i), experiencia_carta_h(i) };
      int f = i == foco;
      float raio = EXP_RAIO / b.h;
      if (f) {   // .focused: scale(1.025), borda do acento, fundo 0.12
        b.w *= EXP_FOCO_ESCALA; b.h *= EXP_FOCO_ESCALA;
        b.x -= (b.w - experiencia_carta_w(i)) * 0.5f;
        b.y -= (b.h - experiencia_carta_h(i)) * 0.5f;
      }
      { float ar, ag, ab;
        gfx_cor(b, raio, 1.0f, 1.0f, 1.0f, (f ? 0.12f : 0.06f) * 1.0f);
        ajustes_acento(&ar, &ag, &ab);
        if (f) gfx_anel(b, raio, 1.0f, ar, ag, ab, 1.0f);
        else   gfx_anel(b, raio, 1.0f, 1.0f, 1.0f, 1.0f, 0.16f); }
      { const char *nome = experiencia_cartao_nome(i), *texto = experiencia_cartao_sub(i);
        TxtLinha s = txt_linha(TXT_ROW_TITULO, nome, 255, 255, 255, 255);
        txt_desenhar_alpha(s, b.x + EXP_PAD, b.y + EXP_PAD, 1.0f);
        if (texto) txt_bloco_corta(EXP_SPAN_FONTE, texto, 170, 170, 170,
                                   b.x + EXP_PAD,
                                   b.y + EXP_PAD + EXP_STRONG_H + EXP_STRONG_VAO,
                                   b.w - 2.0f * EXP_PAD, EXP_SPAN_LINHA, 1.0f,
                                   expDescricaoLinhas()); }
    }
  }
}
#endif
