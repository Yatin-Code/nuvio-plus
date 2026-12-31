// TELA DE ESCOLHA DA EXPERIENCIA (checkpoints 11.1/11.2) — o equivalente
// nativo de js/ui/screens/onboarding/experienceModeSelectionScreen.js: a
// pergunta "Essential ou Advanced?" e, so no Advanced, a escolha do layout
// inicial (Modern/Grid/Classic). Modulo proprio: nada dele existe fora do
// Nuvio Home.
//
// A tela desenha a copia oficial com as medidas do CSS (components-55.css),
// quebra titulo/subtitulo/descricoes na largura oficial (idioma longo reflui
// em vez de sair da tela) e calcula a altura dos cartoes pelas linhas medidas.
// O estado por perfil e a rota de primeira execucao (experienceModeRouting.js)
// ficam na subetapa 11.2, abaixo: o app.c so escolhe a TELA e chama _iniciar.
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
#include "idioma.h"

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
#define EXP_H1_VAO        (2.2f * EXP_REM)                     // h1 margin-bottom 1rem + p margin-top 1.2rem = 49.8
#define EXP_OPCOES_TOPO   (4.2f * EXP_REM)                     // p margin-bottom 1.2rem + .experience-mode-options margin-top 3rem = 95.2
#define EXP_VAO           (1.4f * EXP_REM)                     // gap 1.4rem = 31.72
#define EXP_PAD           (1.5f * EXP_REM)                     // padding do cartao 1.5rem = 33.98
#define EXP_STRONG_VAO    (0.55f * EXP_REM)                    // strong margin-bottom 0.55rem = 12.46
#define EXP_RAIO          EXP_REM                              // border-radius 1rem = 22.66
#define EXP_FOCO_ESCALA   1.025f   // .experience-mode-card.focused transform
// Largura de cartao: o grid minmax() resolve nos MAXIMOS (a tela cabe):
// modo = 28rem em 2 colunas, layout = 20rem em 3 (is-layout).
#define EXP_CARTA_MODO_W  (28.0f * EXP_REM)   // 634.4
#define EXP_CARTA_LAYOUT_W (20.0f * EXP_REM)  // 453.1
// O strong e 1.35rem/700: o TXT_ROW_TITULO (33) e o TXT_G30B (30/700) que
// existe na escala; o de 30 e o que bate com os 30,586 do CSS. A descricao
// herda a fonte do botao (13,33px/400 no oficial); o TXT_AJ_MINI13 (14/400)
// e o mais proximo sem inventar estilo. Entrelinhas do CSS: strong 1.2,
// span 1.45.
#define EXP_STRONG_FONTE  TXT_G30B
#define EXP_STRONG_H      (35.0f)          // caixa de linha do 1.35rem/700 no CSS
#define EXP_SPAN_FONTE    TXT_AJ_MINI13
#define EXP_SPAN_LINHA    (14.0f * 1.45f)  // 20.3
#define EXP_SPAN_MAX      4    // teto de linhas da descricao (idioma longo)
// A pilha h1/p e centralizada como no CSS, mas QUEBRA em vez de sair da tela:
// o padding lateral do .experience-mode-screen e 8vw (153,6 por lado) e a p
// ainda tem max-width 54rem. A copia de qualquer idioma reflui dentro disso.
#define EXP_H1_FONTE      TXT_TITULO1
#define EXP_H1_W          (NV_TELA_BASE_W - 2.0f * 0.08f * NV_TELA_BASE_W)  // 1612.8
#define EXP_SUB_FONTE     TXT_DET_SIN
#define EXP_SUB_W         (54.0f * EXP_REM)                                // 1223.4
#define EXP_H1_LINHA      (EXP_REM * 3.45f)   // 3rem a 1,15 de entrelinha = 78,2
#define EXP_SUB_LINHA     (EXP_REM * 1.64f)   // 1,2rem a 1,36 = 37,2
#define EXP_H1_MAX        3
#define EXP_SUB_MAX       4
// Ambos os cartoes (modo e layout) tem a mesma base sem o span: padding x2,
// strong e a margem dele, mais as duas bordas de 1px.
#define EXP_CARTA_BASE    (2.0f * EXP_PAD + EXP_STRONG_H + EXP_STRONG_VAO + 2.0f)
#define EXP_CARTA_LAYOUT_H EXP_CARTA_BASE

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

int experiencia_modo_definir_settings(int modo) {
  int antes, ok;
  if (modo != EXP_MODO_ESSENCIAL && modo != EXP_MODO_AVANCADO) return 0;
  pthread_mutex_lock(&travaPerfil);
  if (perfilCarregado <= 0) { pthread_mutex_unlock(&travaPerfil); return 0; }
  antes = modoPerfil;
  if (antes == modo) { pthread_mutex_unlock(&travaPerfil); return 1; }
  modoPerfil = modo;
  ok = expGravarPerfil();
  if (!ok) modoPerfil = antes;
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
  int antesModo, antesDes, antesLayout, antesGravado;
  pthread_mutex_lock(&travaPerfil);
  // Cada chave presente muda so a si mesma (mesma regra do laco das ~40
  // opcoes); valores invalidos sao ignorados, como o normalize do web.
  antesModo = modoPerfil; antesDes = addonDesprezado;
  antesLayout = layoutPerfil; antesGravado = layoutGravado;
  if (temModo && (modo == EXP_MODO_ESSENCIAL || modo == EXP_MODO_AVANCADO) &&
      modo != modoPerfil) { modoPerfil = modo; mudou++; }
  if (temDesprezado && (desprezado == 0 || desprezado == 1) &&
      desprezado != addonDesprezado) { addonDesprezado = desprezado; mudou++; }
  if (temLayout && layout >= EXP_ESCOLHA_MODERNO && layout <= EXP_ESCOLHA_CLASSICO &&
      layout != layoutPerfil) { layoutPerfil = layout; mudou++; }
  if (temGravado && (gravado == 0 || gravado == 1) && gravado != layoutGravado) {
    layoutGravado = gravado; mudou++;
  }
  // Mesmo contrato das definicoes locais (experiencia_layout_definir_settings):
  // disco primeiro na verdade — se a gravacao falha, o estado em memoria volta,
  // para o blob da conta nao "aplicar" uma escolha que o arranque seguinte
  // desfaz. Sem perfil carregado nada e escrito: tambem volta.
  if (mudou && !expGravarPerfil()) {
    modoPerfil = antesModo; addonDesprezado = antesDes;
    layoutPerfil = antesLayout; layoutGravado = antesGravado;
    mudou = 0;
  }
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
// Quebra de uma copia centralizada. Mesma regra do text.c (txt_token_tam:
// palavra, ou um caractere CJK; nunca parte uma palavra no meio), para a
// altura da pilha bater com o que o texto desenha. Guarda ate `max` linhas;
// o excedente fica de fora (quem desenha reforca com txt_bloco_corta).
#define EXP_TEXTO_MAXLIN 6
static int expQuebra(TxtEstilo estilo, const char *s, float larg, int max,
                     char linhas[][512]) {
  const char *p;
  int n = 0, espacoAntes = 1;   // o token anterior veio separado por espaco?
  if (!s || !(s = i18n(s)) || !*s || larg <= 0.0f) return 0;
  if (max <= 0 || max > EXP_TEXTO_MAXLIN) max = EXP_TEXTO_MAXLIN;
  linhas[0][0] = 0;
  p = s;
  while (*p && n < max) {
    const char *ini = p;
    char tent[512];
    size_t nl, np;
    int espaco, quebra;
    p += txt_token_tam(p);
    if (p == ini) p++;          // token vazio (fim ou \n): anda um byte
    np = (size_t)(p - ini);
    // QUEBRA DURA NO \n, como txt_bloco: uma traducao pode pedir a linha.
    quebra = (*p == '\n');
    espaco = (*p == ' ' || *p == '\n');
    while (*p == ' ' || *p == '\n') { if (*p == '\n') quebra = 1; p++; }
    nl = strlen(linhas[n]);
    if (nl + np + 2 >= sizeof tent) break;
    memcpy(tent, linhas[n], nl);
    if (nl && espacoAntes) tent[nl++] = ' ';
    memcpy(tent + nl, ini, np);
    tent[nl + np] = 0;
    // A medida e a mesma que o desenho usa (txt_largura, sem rasterizar).
    if (nl && (float)txt_largura(estilo, tent) > larg) {
      if (n + 1 >= max) { n = max; break; }   // teto: resto omitido
      n++;
      memcpy(linhas[n], ini, np);
      linhas[n][np] = 0;
    } else {
      memcpy(linhas[n], tent, nl + np + 1);
    }
    if (quebra && *p && n + 1 < max) { n++; linhas[n][0] = 0; }
    espacoAntes = espaco;
  }
  if (!linhas[0][0]) return 0;
  return n < max ? n + 1 : max;
}

float experiencia_texto_altura(TxtEstilo estilo, const char *texto,
                               float largura, float entrelinha, int maxLinhas) {
  char linhas[EXP_TEXTO_MAXLIN][512];
  int n;
  if (!texto) return 0.0f;
  n = expQuebra(estilo, texto, largura, maxLinhas, linhas);
  // Uma linha usa a altura real do glifo, como a pilha sempre fez; so o texto
  // que quebra paga a entrelinha (que ja nasce maior que o glifo).
  if (n <= 1) return (float)txt_linha(estilo, texto, 0, 0, 0, 255).h;
  return (float)n * entrelinha;
}

int experiencia_texto_linhas(TxtEstilo estilo, const char *texto, float largura,
                             int maxLinhas) {
  char linhas[EXP_TEXTO_MAXLIN][512];
  int n = expQuebra(estilo, texto, largura, maxLinhas, linhas);
  return n < 1 ? 1 : n;
}

float experiencia_texto_central(TxtEstilo estilo, const char *texto, float cx,
                                float y, float largura, float entrelinha,
                                int maxLinhas, int r, int g, int b, float alfa) {
  char linhas[EXP_TEXTO_MAXLIN][512];
  int n, i;
  if (!texto) return 0.0f;
  n = expQuebra(estilo, texto, largura, maxLinhas, linhas);
  if (n <= 1) {
    TxtLinha l = txt_linha(estilo, texto, r, g, b, 255);
    txt_desenhar_alpha(l, cx - (float)l.w * 0.5f, y, alfa);
    return (float)l.h;
  }
  for (i = 0; i < n; i++) {
    TxtLinha l = txt_linha(estilo, linhas[i], r, g, b, 255);
    txt_desenhar_alpha(l, cx - (float)l.w * 0.5f, y + (float)i * entrelinha, alfa);
  }
  return (float)n * entrelinha;
}

static float expCartaW(void) {
  return etapa == EXP_ETAPA_MODO ? EXP_CARTA_MODO_W : EXP_CARTA_LAYOUT_W;
}

// Linhas que a descricao mais longa pede na largura util do cartao. A copia
// do outro cartao nao pode encurtar a fileira: o CSS deixa os dois com a
// altura do maior, e o texto de qualquer idioma reflui em vez de vazar.
static int expDescricaoLinhas(void) {
  float largura = EXP_CARTA_MODO_W - 2.0f * EXP_PAD;
  int na = experiencia_texto_linhas(EXP_SPAN_FONTE, EXP_TXT_SUB_ESSENCIAL,
                                    largura, EXP_SPAN_MAX);
  int nb = experiencia_texto_linhas(EXP_SPAN_FONTE, EXP_TXT_SUB_AVANCADO,
                                    largura, EXP_SPAN_MAX);
  return na > nb ? na : nb;
}

static float expCartaH(void) {
  if (etapa == EXP_ETAPA_LAYOUT) return EXP_CARTA_LAYOUT_H;
  return EXP_CARTA_BASE + (float)expDescricaoLinhas() * EXP_SPAN_LINHA;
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
    // Titulo e subtitulo quebram na largura oficial e cada linha e centrada:
    // a copia de um idioma longo reflui para baixo em vez de sair da tela.
    float h1h = experiencia_texto_altura(EXP_H1_FONTE, experiencia_titulo(),
                                         EXP_H1_W, EXP_H1_LINHA, EXP_H1_MAX);
    float subh = experiencia_texto_altura(EXP_SUB_FONTE, experiencia_subtitulo(),
                                          EXP_SUB_W, EXP_SUB_LINHA, EXP_SUB_MAX);
    float cartas = expCartaH();
    float total = EXP_LOGO_H + EXP_LOGO_VAO + h1h + EXP_H1_VAO
                + subh + EXP_OPCOES_TOPO + cartas;
    float topo = (NV_TELA_H - total) * 0.5f;
    float y;
    int n = experiencia_cartoes(), i;
    if (topo < EXP_VH * 7.0f) topo = EXP_VH * 7.0f;   // padding 7vh do CSS
    y = topo;

    expLogo((GfxRect){ (NV_TELA_W - EXP_LOGO_W) * 0.5f, y, EXP_LOGO_W, EXP_LOGO_H }, 1.0f);
    y += EXP_LOGO_H + EXP_LOGO_VAO;
    experiencia_texto_central(EXP_H1_FONTE, experiencia_titulo(), NV_TELA_W * 0.5f,
                              y, EXP_H1_W, EXP_H1_LINHA, EXP_H1_MAX, 255, 255, 255, 1.0f);
    y += h1h + EXP_H1_VAO;
    experiencia_texto_central(EXP_SUB_FONTE, experiencia_subtitulo(), NV_TELA_W * 0.5f,
                              y, EXP_SUB_W, EXP_SUB_LINHA, EXP_SUB_MAX, 170, 170, 170, 1.0f);
    y += subh + EXP_OPCOES_TOPO;

    for (i = 0; i < n; i++) {
      float cw = experiencia_carta_w(i);
      GfxRect b = { experiencia_carta_x(i), y, cw, cartas };
      int f = i == foco;
      float raio = EXP_RAIO / b.h;
      if (f) {   // .focused: scale(1.025), borda do acento, fundo 0.12
        b.w *= EXP_FOCO_ESCALA; b.h *= EXP_FOCO_ESCALA;
        b.x -= (b.w - cw) * 0.5f;
        b.y -= (b.h - cartas) * 0.5f;
      }
      { float ar, ag, ab;
        gfx_cor(b, raio, 1.0f, 1.0f, 1.0f, (f ? 0.12f : 0.06f) * 1.0f);
        ajustes_acento(&ar, &ag, &ab);
        if (f) gfx_anel(b, raio, 1.0f, ar, ag, ab, 1.0f);
        else   gfx_anel(b, raio, 1.0f, 1.0f, 1.0f, 1.0f, 0.16f); }
      { const char *nome = experiencia_cartao_nome(i), *texto = experiencia_cartao_sub(i);
        TxtLinha s = txt_linha(EXP_STRONG_FONTE, nome, 255, 255, 255, 255);
        txt_desenhar_alpha(s, b.x + EXP_PAD, b.y + EXP_PAD, 1.0f);
        if (texto) txt_bloco_corta(EXP_SPAN_FONTE, texto, 170, 170, 170,
                                   b.x + EXP_PAD,
                                   b.y + EXP_PAD + (float)s.h + EXP_STRONG_VAO,
                                   b.w - 2.0f * EXP_PAD, EXP_SPAN_LINHA, 1.0f,
                                   expDescricaoLinhas()); }
    }
  }
}
#endif
