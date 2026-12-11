#include "perfilsel.h"
#include "login.h"
#include "idioma.h"
#include "perfis.h"
#include "sync.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "gif.h"
#include "anim.h"
#include "layout.h"
#include "ajustes.h"
#include "sessao.h"
#include "catalogo.h"
#include "iconeapp.h"
#include "cachearte.h"
#include "ponteiro.h"
#include "plrui.h"
#include "perfilcont.h"
#include "psparede.h"
#include "psestilos.h"
#ifdef NV_TPK_NUVIO_HOME
#include "teclado.h"
#include "logoapp.h"
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>

// --- MEDIDAS -----------------------------------------------------------------
//
// UMA FILEIRA, nunca uma grade. A grade 4x4 que estava aqui obrigava o D-pad a
// ter quatro direcoes numa tela cuja pergunta e linear ("qual destes?"), e com
// 5 perfis deixava um orfao sozinho na segunda linha. Numa fileira o CIMA e o
// BAIXO ficam livres — e e por isso que o teclado do PIN pode nascer embaixo
// sem disputar tecla com nada.
//
// O diametro do avatar SAI DA CONTA, nao de uma constante: com 2 perfis a tela
// tem espaco para circulos enormes e com 8 nao tem. O teto de 288 existe porque
// acima disso o nome embaixo comeca a parecer legenda de foto; o piso de 168 e
// o menor circulo em que a inicial ainda se le a 3 m.
#define PS_AV_MAX      288.0f
#define PS_AV_MIN      168.0f
#define PS_VAO_RAZAO     0.34f   // vao entre avatares, em fracao do diametro
#define PS_VAO_MIN       28.0f
// O VAO CRESCE QUANDO SOBRA LARGURA. Com dois perfis o diametro bate no teto de
// 288 e sobram mais de 1100 px de tela vazia — mas o vao continuava em 0.34*d, e
// os dois circulos ficavam encostados no meio com o halo do focado invadindo o
// vizinho. Deixar o vao usar parte da folga separa os dois sem mexer no tamanho.
// O teto de 0.62 e o ponto em que a fileira comeca a ler como dois elementos
// soltos em vez de uma lista.
#define PS_VAO_RAZAO_MAX 0.62f
// CLONE-01 — official 1.4.9 chooser copy from references/official-tv-photos/
// 01 and 02 (title, subtitle, PRIMARY badge and hold hint). The title already
// had an i18n key; the other three have no key in idioma_tab.h, so the official
// English strings are kept here as constants rather than invented translations.
#ifdef NV_TPK_NUVIO_HOME
#define CLONE01_SUBTITULO  "Select a profile to continue"
#define CLONE01_PRIMARIO   "PRIMARY"
#define CLONE01_DICA       "Hold to manage profile"
static const char *clone01Titulo(void) { return i18n("Quem está assistindo?"); }
static const char *clone01Subtitulo(void) { return CLONE01_SUBTITULO; }
static const char *clone01Primario(void) { return CLONE01_PRIMARIO; }
static const char *clone01Dica(void) { return CLONE01_DICA; }
// components-03.css .profile-badge: margin-top 16px under the name. The native
// PIN pill uses PS_SELO_GAP (12px); the PRIMARY badge had half of that (6px),
// which left the yellow label almost touching the name.
#define CLONE01_SELO_GAP   16.0f
// profileSelectionScreen.js PROFILE_PIN_TEXT: the unlock overlay names the
// profile directly and gives the TV-specific remote/keyboard instruction.
static const char *clone01PinTitulo(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "Enter your PIN to access %s.", nome && nome[0] ? nome : "profile");
  return t;
}
static const char *clone01PinSuporte(void) { return "Use your remote or keyboard to enter 4 digits."; }
static const char *clone01PinVerificando(void) { return "Verifying…"; }
static const char *clone01PinErro(void) { return "Invalid PIN. Try again."; }
static const char *clone01PinFalha(void) { return "Could not verify PIN. Try again."; }
// 10.12 Set PIN (PROFILE_PIN_TEXT): the two-entry create/confirm overlay,
// its progress and error slots, and the dialog's button label.
static const char *clone01PinTituloCriar(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "Create a 4-digit PIN for %s.", nome && nome[0] ? nome : "profile");
  return t;
}
static const char *clone01PinTituloConfirmar(void) { return "Confirm your new PIN."; }
static const char *clone01PinSuporteCriar(void) { return "This PIN will be required before opening this profile."; }
static const char *clone01PinSuporteConfirmar(void) { return "Re-enter the same 4 digits to finish setup."; }
static const char *clone01PinGravando(void) { return "Saving…"; }
static const char *clone01PinDivergente(void) { return "PINs did not match. Enter a new PIN again."; }
static const char *clone01PinFalhaGravar(void) { return "Could not save PIN. Try again."; }
static const char *clone01PinBotaoSet(void) { return "Set PIN"; }
// PROFILE_PIN_TEXT.saved (profileSelectionScreen.js:107): the toast the
// official set route shows on acceptance (Methods-06:36).
static const char *clone01PinSalvo(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "PIN saved for %s.", nome && nome[0] ? nome : "profile");
  return t;
}
// 10.13 Change PIN (PROFILE_PIN_TEXT): the locked profile's dialog label and
// the verify-change overlay's copy.
static const char *clone01PinBotaoMudar(void) { return "Change PIN"; }
static const char *clone01PinTituloMudar(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "Enter current PIN to change PIN for %s.", nome && nome[0] ? nome : "profile");
  return t;
}
static const char *clone01PinSuporteMudar(void) { return "Enter the current 4-digit PIN before setting a new one."; }
static const char *clone01PinErroAtual(void) { return "Current PIN is incorrect."; }
// 10.14 Remove PIN (PROFILE_PIN_TEXT): the protected profile's dialog label,
// the verify-remove overlay's copy and its action toast.
static const char *clone01PinBotaoRemover(void) { return "Remove PIN"; }
static const char *clone01PinTituloRemover(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "Enter current PIN to remove lock for %s.", nome && nome[0] ? nome : "profile");
  return t;
}
static const char *clone01PinSuporteRemover(void) { return "Enter the current 4-digit PIN to remove this lock."; }
static const char *clone01PinRemovida(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "PIN lock removed for %s.", nome && nome[0] ? nome : "profile");
  return t;
}
// 10.15 Delete (PROFILE_PIN_TEXT verify-delete): a locked profile's Delete
// row first runs this single-entry verify (Methods-06:97-105), then the
// official delete confirmation opens. The row labels are the official
// en fallbacks (Methods-05:146-186, Methods-06:207-222).
static const char *clone01PinTituloApagar(const char *nome) {
  static char t[128];
  snprintf(t, sizeof t, "Enter current PIN to delete %s.", nome && nome[0] ? nome : "profile");
  return t;
}
static const char *clone01PinSuporteApagar(void) { return "Enter the current 4-digit PIN before deleting this profile."; }
static const char *clone01OpcoesBotaoCopiar(void) { return "Copy Settings"; }
static const char *clone01OpcoesBotaoApagar(void) { return "Delete"; }
static const char *clone01ApagarTitulo(void) { return "Delete Profile?"; }
static const char *clone01ApagarSubtitulo(void) {
  return "This will permanently delete this profile and all its data including library, watch history, and addon settings. This cannot be undone.";
}
static const char *clone01ApagarBotao(void) { return "Delete Profile"; }
static const char *clone01PinEsqueci(void) { return "Forgot PIN? Reset it from your Nuvio account page."; }
static const char *clone01PinVoltar(void) { return "Press back to cancel"; }
static void clone01PinDotCor(int erro, float *r, float *g, float *b) {
  if (erro) { *r = 0.89f; *g = 0.36f; *b = 0.36f; }
  else { *r = 1.0f; *g = 1.0f; *b = 1.0f; }
}
static float clone01SeloGap(void) { return CLONE01_SELO_GAP; }
static float clone01SeloY(float nomeTopo, float nomeH) {
  return nomeTopo + nomeH + CLONE01_SELO_GAP;
}

// CLONE-02 (profile editor shell).  These are the ATV values from
// components-04.css, expressed at the reference 1920x1080 viewport.  The
// helpers keep the panel geometry deterministic while the real profile/avatar
// repositories are wired in a later checkpoint.
#define CLONE01_EDITOR_W_RATIO 0.92f
#define CLONE01_EDITOR_W_MAX 1960.0f
#define CLONE01_EDITOR_PAD_RATIO 0.0333f
#define CLONE01_EDITOR_PAD_MAX 64.0f
#define CLONE01_EDITOR_RADIUS_RATIO 0.0208f
#define CLONE01_EDITOR_RADIUS_MAX 40.0f
#define CLONE01_EDITOR_PREVIEW_W_RATIO 0.2917f
#define CLONE01_EDITOR_PREVIEW_W_MAX 560.0f
#define CLONE01_EDITOR_AVATAR_RATIO 0.1094f
#define CLONE01_EDITOR_AVATAR_MAX 210.0f
#define CLONE01_EDITOR_BODY_H_RATIO 0.375f
#define CLONE01_EDITOR_BODY_H_MAX 720.0f

static float clone01EditorPanelW(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_W_RATIO, CLONE01_EDITOR_W_MAX);
}
static float clone01EditorPad(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_PAD_RATIO, CLONE01_EDITOR_PAD_MAX);
}
static float clone01EditorRadius(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_RADIUS_RATIO, CLONE01_EDITOR_RADIUS_MAX);
}
static float clone01EditorPreviewW(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_PREVIEW_W_RATIO, CLONE01_EDITOR_PREVIEW_W_MAX);
}
static float clone01EditorAvatar(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_AVATAR_RATIO, CLONE01_EDITOR_AVATAR_MAX);
}
static float clone01EditorBodyH(float viewportW) {
  return fminf(viewportW * CLONE01_EDITOR_BODY_H_RATIO, CLONE01_EDITOR_BODY_H_MAX);
}

typedef enum {
  CLONE01_EDITOR_SUBMIT = 0,
  CLONE01_EDITOR_NAME,
  CLONE01_EDITOR_COPY,
  CLONE01_EDITOR_CANCEL,
  CLONE01_EDITOR_TAB_AVATAR,
  CLONE01_EDITOR_TAB_BACKGROUND,
  CLONE01_EDITOR_CATEGORY,
  CLONE01_EDITOR_AVATAR,
  CLONE01_EDITOR_BACKGROUND
} Clone01EditorFocusKind;

typedef struct {
  Clone01EditorFocusKind kind;
  int index;
} Clone01EditorFocus;

typedef struct {
  int hasCopy;
  int hasTabs;
  int backgroundTab;
  int categoryCount;
  int avatarCount;
  int backgroundCount;
  int avatarColumns;
  int backgroundColumns;
  int canSubmit;
  int selectedContent;   // is-selected content node, -1 none
} Clone01EditorLayout;

static Clone01EditorFocus clone01EditorFocus(Clone01EditorFocusKind kind, int index) {
  Clone01EditorFocus f = { kind, index };
  return f;
}

static int clone01EditorSameFocus(Clone01EditorFocus a, Clone01EditorFocus b) {
  return a.kind == b.kind && a.index == b.index;
}

// -03 getPreferredEditorContentButton / -04 getPreferredEditorAvatarButton:
// the preferred content node is the is-selected one, else the first.  The
// middle "nearest by horizontal center" step needs live tile geometry and
// stays with the catalog checkpoint.
static int clone01EditorConteudoPreferido(Clone01EditorLayout l,
                                          Clone01EditorFocus *out) {
  int count = l.backgroundTab ? l.backgroundCount : l.avatarCount;
  if (!out || count <= 0) return 0;
  *out = clone01EditorFocus(
      l.backgroundTab ? CLONE01_EDITOR_BACKGROUND : CLONE01_EDITOR_AVATAR,
      l.selectedContent >= 0 && l.selectedContent < count ? l.selectedContent : 0);
  return 1;
}

// The shell as the official code renders it with no live catalog:
// getAvatarCategories([]) is just ["all"], the avatar grid is empty, the
// background tab needs hasProfileBackgroundAccess (the native profile does
// not carry it yet) and submit stays in the official disabled state until
// the profile update RPC exists.
static Clone01EditorLayout clone01EditorLayoutBase(void) {
  Clone01EditorLayout l = { 0, 0, 0, 1, 0, 0, 4, 3, 0, -1 };
  return l;
}

// Shell metrics in px at the ATV viewport: components-04.css
// .profile-editor-preview (104px top / 48px side padding, 36px flex gap) and
// components-05.css field shell, divider, pane gaps and empty state.
#define CLONE01_EDITOR_PREVIEW_PAD_TOP 104.0f
#define CLONE01_EDITOR_PREVIEW_PAD_X   48.0f
#define CLONE01_EDITOR_PREVIEW_GAP     36.0f
#define CLONE01_EDITOR_PANE_GAP        24.0f
#define CLONE01_EDITOR_ROW_GAP         16.0f
#define CLONE01_EDITOR_ROW_PAD_B        8.0f
#define CLONE01_EDITOR_DIVIDER_GAP     36.0f
#define CLONE01_EDITOR_DIVIDER_W        2.0f
#define CLONE01_EDITOR_DIVIDER_H       640.0f
#define CLONE01_EDITOR_DIVIDER_TOP     68.0f
#define CLONE01_EDITOR_FIELD_PAD       28.0f
#define CLONE01_EDITOR_FIELD_RADIUS    26.0f
#define CLONE01_EDITOR_FIELD_BORDER     2.0f
#define CLONE01_EDITOR_BTN_PAD_V       24.0f
#define CLONE01_EDITOR_BTN_RADIUS      24.0f
#define CLONE01_EDITOR_BTN_BORDER       1.0f
// Official input/button text is 30px at line-height 1.2 -> a 36px line box
// (components-05.css:30-39 input, :329-339 button).  Heights below are
// border-box from that line box, never from native glyph metrics.
#define CLONE01_EDITOR_INPUT_LINE      36.0f
#define CLONE01_EDITOR_EMPTY_H        188.0f
#define CLONE01_EDITOR_EMPTY_RADIUS    20.0f
#define CLONE01_EDITOR_HINT_GAP         8.0f
#define CLONE01_EDITOR_HINT_MIN_H      48.0f

static float clone01EditorPreviewInnerW(float viewportW) {
  return clone01EditorPreviewW(viewportW) - 2.0f * CLONE01_EDITOR_PREVIEW_PAD_X;
}
static float clone01EditorBodyX(float viewportW) {
  return (viewportW - clone01EditorPanelW(viewportW)) * 0.5f
         + clone01EditorPad(viewportW);
}
static float clone01EditorDividerX(float viewportW) {
  return clone01EditorBodyX(viewportW) + clone01EditorPreviewW(viewportW)
         + CLONE01_EDITOR_DIVIDER_GAP;
}
static float clone01EditorPickerX(float viewportW) {
  return clone01EditorDividerX(viewportW) + CLONE01_EDITOR_DIVIDER_W
         + CLONE01_EDITOR_DIVIDER_GAP;
}
static float clone01EditorPickerW(float viewportW) {
  return (viewportW + clone01EditorPanelW(viewportW)) * 0.5f
         - clone01EditorPad(viewportW) - clone01EditorPickerX(viewportW);
}
// Border-box: field 36 + 2*28 + 2*2 = 96; button 36 + 2*24 + 2*1 = 86.
static float clone01EditorFieldH(void) {
  return CLONE01_EDITOR_INPUT_LINE + 2.0f * CLONE01_EDITOR_FIELD_PAD
         + 2.0f * CLONE01_EDITOR_FIELD_BORDER;
}
static float clone01EditorBotaoH(void) {
  return CLONE01_EDITOR_INPUT_LINE + 2.0f * CLONE01_EDITOR_BTN_PAD_V
         + 2.0f * CLONE01_EDITOR_BTN_BORDER;
}

// -02 renderEditorOverlay: a chip's is-selected follows editorState.category,
// not focus, and openEditEditor pins the category to "all" (index 0).
static int clone01EditorCategoriaSelecionada(int focoKind, int focoIndex,
                                             int index) {
  (void)focoKind; (void)focoIndex;
  return index == 0;
}

// Mirrors profileSelectionScreenMethods-04's moveEditorFocus for the fixed
// shell: header/preview controls stay on the left, the tab/category/content
// pane stays on the right, and grid movement preserves the nearest column
// where possible.  Returning 0 means the official handler would keep focus in
// place (including every move onto a disabled submit, which cannot take
// focus).
static int clone01EditorMove(Clone01EditorLayout l, Clone01EditorFocus current,
                             int direction, Clone01EditorFocus *out) {
  Clone01EditorFocus target = current;
  int n = l.categoryCount;
  int contentCount = l.backgroundTab ? l.backgroundCount : l.avatarCount;
  int cols = l.backgroundTab ? l.backgroundColumns : l.avatarColumns;
  int row, col, rows;
  if (!out) return 0;
  switch (current.kind) {
    case CLONE01_EDITOR_SUBMIT:
      if (!l.canSubmit) return 0;
      if (direction == SDLK_LEFT) target = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
      else if (direction == SDLK_DOWN || direction == SDLK_RIGHT)
        target = l.hasTabs
          ? clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                : CLONE01_EDITOR_TAB_AVATAR, 0)
          : n > 0 ? clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0) : current;
      else return 0;
      break;
    case CLONE01_EDITOR_NAME:
      if (direction == SDLK_UP) {
        if (!l.canSubmit) return 0;
        target = clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0);
      }
      else if (direction == SDLK_DOWN)
        target = l.hasCopy ? clone01EditorFocus(CLONE01_EDITOR_COPY, 0)
                           : clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0);
      else if (direction == SDLK_RIGHT)
        target = l.hasTabs
          ? clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                : CLONE01_EDITOR_TAB_AVATAR, 0)
          : n > 0 ? clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0) : current;
      else return 0;
      break;
    case CLONE01_EDITOR_COPY:
      if (direction == SDLK_UP || direction == SDLK_LEFT)
        target = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
      else if (direction == SDLK_DOWN)
        target = clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0);
      else if (direction == SDLK_RIGHT)
        target = l.hasTabs
          ? clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                : CLONE01_EDITOR_TAB_AVATAR, 0)
          : n > 0 ? clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0) : current;
      else return 0;
      break;
    case CLONE01_EDITOR_CANCEL:
      if (direction == SDLK_UP)
        target = l.hasCopy ? clone01EditorFocus(CLONE01_EDITOR_COPY, 0)
                           : clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
      else if (direction == SDLK_LEFT) target = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
      else if (direction == SDLK_RIGHT || direction == SDLK_DOWN)
        target = l.hasTabs
          ? clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                : CLONE01_EDITOR_TAB_AVATAR, 0)
          : n > 0 ? clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0) : current;
      else return 0;
      break;
    case CLONE01_EDITOR_TAB_AVATAR:
    case CLONE01_EDITOR_TAB_BACKGROUND:
      if (direction == SDLK_LEFT) {
        if (current.kind == CLONE01_EDITOR_TAB_BACKGROUND)
          target = clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0);
        else target = clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0);
      } else if (direction == SDLK_RIGHT) {
        if (current.kind == CLONE01_EDITOR_TAB_AVATAR && l.hasTabs)
          target = clone01EditorFocus(CLONE01_EDITOR_TAB_BACKGROUND, 0);
        else return 0;
      } else if (direction == SDLK_UP) {
        // -04: tab up -> submitButton; a disabled submit takes no focus.
        if (!l.canSubmit) return 0;
        target = clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0);
      } else if (direction == SDLK_DOWN) {
        // -03 getPreferredEditorContentButton: selected content, else first.
        if (!clone01EditorConteudoPreferido(l, &target)) return 0;
      } else return 0;
      break;
    case CLONE01_EDITOR_CATEGORY:
      if (n <= 0 || current.index < 0 || current.index >= n) return 0;
      if (direction == SDLK_LEFT)
        target = current.index > 0
          ? clone01EditorFocus(CLONE01_EDITOR_CATEGORY, current.index - 1)
          : clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0);
      else if (direction == SDLK_RIGHT) {
        if (current.index + 1 >= n) return 0;
        target = clone01EditorFocus(CLONE01_EDITOR_CATEGORY, current.index + 1);
      } else if (direction == SDLK_UP)
        target = l.hasTabs
          ? clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                : CLONE01_EDITOR_TAB_AVATAR, 0)
          : l.canSubmit ? clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0) : current;
      else if (direction == SDLK_DOWN) {
        // -04: category down -> getPreferredEditorAvatarButton (the selected
        // avatar, else the first; nearest-by-center needs live geometry).
        if (!clone01EditorConteudoPreferido(l, &target)) target = current;
      }
      else return 0;
      break;
    case CLONE01_EDITOR_AVATAR:
    case CLONE01_EDITOR_BACKGROUND:
      if (contentCount <= 0 || cols <= 0 || current.index < 0 || current.index >= contentCount) return 0;
      row = current.index / cols;
      col = current.index % cols;
      rows = (contentCount + cols - 1) / cols;
      if (direction == SDLK_LEFT) {
        if (col > 0) target = clone01EditorFocus(current.kind, current.index - 1);
        else target = clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0);
      } else if (direction == SDLK_RIGHT) {
        if (col + 1 >= cols || current.index + 1 >= contentCount) return 0;
        target = clone01EditorFocus(current.kind, current.index + 1);
      } else if (direction == SDLK_UP) {
        if (row > 0) {
          int prior = current.index - cols;
          if (prior >= contentCount) prior = contentCount - 1;
          target = clone01EditorFocus(current.kind, prior);
        } else if (current.kind == CLONE01_EDITOR_AVATAR) {
          // -04: avatar up past row 0 prefers the category row
          // (getPreferredEditorCategoryButton: selected, else first), then
          // the tab row.  The shell's single "all" chip is the selected one.
          if (n > 0) target = clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0);
          else if (l.hasTabs)
            target = clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                        : CLONE01_EDITOR_TAB_AVATAR, 0);
          else return 0;
        } else {
          // -04: background up past row 0 prefers the tab row, then the
          // submit button (which takes no focus while disabled).
          if (l.hasTabs)
            target = clone01EditorFocus(l.backgroundTab ? CLONE01_EDITOR_TAB_BACKGROUND
                                                        : CLONE01_EDITOR_TAB_AVATAR, 0);
          else if (l.canSubmit) target = clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0);
          else return 0;
        }
      } else if (direction == SDLK_DOWN) {
        int next = current.index + cols;
        if (row + 1 >= rows || next >= contentCount) return 0;
        target = clone01EditorFocus(current.kind, next);
      } else return 0;
      break;
    default:
      return 0;
  }
  *out = target;
  return !clone01EditorSameFocus(current, target);
}
#endif

#ifdef NV_TPK_NUVIO_HOME
// The 96px top inset leaves room for the wordmark above the heading.
#define PS_TITULO_Y     240.0f
#define PS_SUB_Y        350.0f
#else
#define PS_TITULO_Y     148.0f
#define PS_SUB_Y        258.0f
#endif
#define PS_FILA_Y       396.0f   // topo do avatar SEM foco
#define PS_NOME_GAP      36.0f   // base do avatar -> topo do nome
#define PS_SELO_GAP      12.0f   // base do nome -> topo do selo de PIN
#define PS_DICA_Y       948.0f
#define PS_ILHA_H        68.0f
#define PS_ILHA_PAD      30.0f
#define PS_ARTE_H       648.0f   // faixa da arte de fundo do perfil focado
// "CONTINUAR" SOB CADA AVATAR (2.0.3, variante D2 aprovada pelo dono): um bloco
// pequeno sob o nome — capa 2:3 a esquerda, titulo e "T2 · E5 · 23 min" a
// direita, um fio de 2 px de progresso — apagado fora do foco. Os avatares
// continuam sendo o protagonista; nada de cartao/material por baixo.
#define PS_CONT_CAPA_W  62.0f
#define PS_CONT_CAPA_H  93.0f
#define PS_CONT_CAPA_RAIO 6.0f
#define PS_CONT_GAP     12.0f   // capa -> texto
#define PS_CONT_NOME_GAP 22.0f  // base do nome -> topo do bloco
#define PS_CONT_FIO      2.0f
#define PS_CONT_TEXTO_MAX 300.0f
#define PS_CONT_APAGADO  0.50f  // opacidade sem foco
#define PS_HALO_N            3   // poucos aneis suaves, sem efeito de alvo
#define PS_HALO_ATE      0.66f   // quanto o ultimo anel passa do avatar
#define PS_HALO_ALFA     0.040f

#ifdef NV_TPK_NUVIO_HOME
// MEDIDAS OFICIAIS DA ESCOLHA (review 2026-12-02, profile-comparison.png).
// A fileira oficial NAO estica os avatares pela largura: o cartao tem tamanho
// fixo (components-03.css:40-113) e o que muda com a quantidade e o modo
// compacto (5+ cartoes, .profile-grid-compact). Vao e o gap da grade
// (components-02.css:461; compacto components-03.css:1-4).
#define PS_HOME_AVATAR      192.0f  // .profile-avatar
#define PS_HOME_AV_FOCO     204.0f  // .profile-card.focused .profile-avatar
#define PS_HOME_COMPACTO    146.0f  // .profile-grid-compact .profile-avatar
#define PS_HOME_COMP_FOCO   156.0f
#define PS_HOME_ANEL_FOCO    6.0f   // .profile-card.focused .profile-avatar-ring border-width
#define PS_HOME_VAO         56.0f   // .profile-grid gap
#define PS_HOME_VAO_COMPACTO 24.0f  // .profile-grid-compact gap
#define PS_HOME_CARTAO          304.0f  // .profile-card width
#define PS_HOME_CARTAO_COMPACTO 248.0f  // .profile-grid-compact .profile-card
#define PS_HOME_MARCA_H     88.0f   // .profile-logo height
#define PS_HOME_MARCA_RAZAO (1085.0f / 344.0f)  // components-02.css:365
#define PS_HOME_MARCA_VAO   56.0f   // .profile-brand-lockup margin-bottom
#define PS_HOME_MARCAS_Y (PS_TITULO_Y - PS_HOME_MARCA_H - PS_HOME_MARCA_VAO)
#define PS_HOME_DOT         52.0f   // .profile-primary-dot
#define PS_HOME_DOT_COMPACTO 42.0f
#define PS_HOME_DOT_BORDA    4.0f   // border var(--bg-color)
#define PS_HOME_DOT_BORDA_C  3.0f
#define PS_HOME_DOT_X       28.0f   // star glyph = font-size 28px
#define PS_HOME_DOT_X_COMPACTO 22.0f
// .profile-primary-dot right:-16 bottom:-14 sobre o anel 228 (aro de 18 px
//alem do avatar 192): ancora no avatar -> x = av.w - 18, y = av.h - 20.
// Compacto (ring 174/av 146, right:-10 bottom:-10): mesmos -18, y -18.
#define PS_HOME_DOT_DX     -18.0f
#define PS_HOME_DOT_DY     -20.0f
#define PS_HOME_DOT_DY_COMPACTO -18.0f
// .profile-avatar-add::before/::after: as duas barras do "+"
// (52x6 / 6x52; compacto 42x5, components-03.css:145-175).
#define PS_HOME_PLUS_H       6.0f
#define PS_HOME_PLUS_V      52.0f
#define PS_HOME_PLUS_H_COMPACTO 5.0f
#define PS_HOME_PLUS_V_COMPACTO 42.0f
// MAX_PROFILES (profileManager.js:9). getFirstAvailableProfileIndex procura
// de 2 a 6 (profileManager.js:103-114).
#define PS_HOME_MAX 6
// A fileira oficial senta mais baixo que a nativa (anel em ~533 na captura
// 10-profiles.png). O bloco "continuar" aprovado pelo dono (2.0.3) ocupa
// ~115 px a mais entre o selo e a dica; 480 encaixa tudo acima da dica
// (948) sem devolver o espaco vazio que as medidas fixas deixariam.
#define PS_HOME_FILA_Y     480.0f
// "Add Profile" (Methods-01 renderAddProfileCard, t("profile_add_new")).
static const char *clone01Adicionar(void) { return "Add Profile"; }
// O slot do cartao "Add Profile" existe quando ha perfis e cabem mais
// (Methods-01 render: canAddProfile = visibleProfiles.length < MAX_PROFILES).
static int clone01UltimoSlot(int m) {
  return m - 1 + (m > 0 && m < PS_HOME_MAX ? 1 : 0);
}
// Foco cresce para o cartao novo; a contagem decide o modo compacto. Sem
// perfil nenhum nao ha slot (o card so existe com a fila na tela).
static int clone01Itens(int m) { return m + (m > 0 && m < PS_HOME_MAX ? 1 : 0); }
// Card pitch is the fixed card width plus the grid gap (304+56, compact
// 248+24), not the avatar diameter: avatars are centred inside their card.
static float clone01Passo(int m) {
  return clone01Itens(m) >= 5 ? PS_HOME_CARTAO_COMPACTO + PS_HOME_VAO_COMPACTO
                              : PS_HOME_CARTAO + PS_HOME_VAO;
}
// .profile-name (components-03.css): 34/500, compacto 26/500 — nao o
// TXT_HEADLINE (38) generico, que truncava "Add Profile" no modo compacto.
static TxtEstilo clone01NomeEstilo(int m) {
  return clone01Itens(m) >= 5 ? TXT_PG_RELOGIO : TXT_PAINEL_TITULO;
}
// O rotulo "Nada a continuar" era um extra nativo: a escolha oficial nao
// tem slot nenhum sob o nome alem do selo (Methods-01 renderProfileCard).
static int clone01ContNada(int nada) { (void)nada; return 0; }

// .profile-primary-dot (components-03.css:226-244): the orange star badge on
// the bottom-right of the avatar ring — 52px (#ffb300), a 4px border in the
// page background colour, a white star glyph at 28px.  The glyph comes from
// the in-tree icon set (gfx_icone, deploy/app/art/icones/aj_star.png): the
// embedded fonts carry no U+2605 (the same trap gfx.h records for U+25B6),
// so the star is a texture, never a glyph lottery.  Compact: 42/3/22,
// right:-10 bottom:-10.
static void clone01PrimarioDesenha(GfxRect av, int compacto, float a) {
  float dot = compacto ? PS_HOME_DOT_COMPACTO : PS_HOME_DOT;
  float borda = compacto ? PS_HOME_DOT_BORDA_C : PS_HOME_DOT_BORDA;
  float dy = compacto ? PS_HOME_DOT_DY_COMPACTO : PS_HOME_DOT_DY;
  float estrela = compacto ? PS_HOME_DOT_X_COMPACTO : PS_HOME_DOT_X;
  GfxRect borda1 = { av.x + av.w + PS_HOME_DOT_DX, av.y + av.h + dy, dot, dot };
  float interno = dot - 2.0f * borda;
  GfxRect disco2 = { borda1.x + borda, borda1.y + borda, interno, interno };
  GfxRect ic = { borda1.x + (dot - estrela) * 0.5f,
                 borda1.y + (dot - estrela) * 0.5f, estrela, estrela };
  gfx_rect(borda1, 0, GFX_DISCO, 0, 0, 0, 0, 0.051f, 0.051f, 0.055f, a);
  gfx_rect(disco2, 0, GFX_DISCO, 0, 0, 0, 0, 1.0f, 179.0f / 255.0f, 0.0f, a);
  gfx_icone(ic, "aj_star", 1, 1, 1, a);
}
#endif

// MURAL DE CAPAS. A tela de perfis abre antes de a primeira fileira terminar,
// portanto isto e um efeito de passagem, nao uma nova colecao: os URLs sao
// copiados dos mesmos CatItem.poster que a Home usa e as texturas entram no
// mesmo tex_cache, no mesmo bucket de largura do cartaz vertical da Home.
// Catalogo vazio deixa os pontos e o fundo aparecerem imediatamente; as capas
// entram so quando o catalogo e a textura compartilhada estiverem prontos.
#define PS_MURAL_MAX       9
#define PS_MURAL_CARD_W_A 216.0f
#define PS_MURAL_CARD_H_A 324.0f
#define PS_MURAL_CARD_W_B 240.0f
#define PS_MURAL_CARD_H_B 360.0f
#define PS_MURAL_GAP      40.0f
#define PS_PART_MAX       32
#define PS_BURST_MAX      24
#define PS_MURAL_RAIO    0.080f

typedef struct {
  char url[512];
  float fase;
} PSMuralCapa;

typedef struct {
  float x, y, velocidade, tamanho, fase;
  float orbita, angular, profundidade;
  int cor;
} PSParticula;

typedef struct {
  float x, y, vx, vy, tamanho, cor;
} PSBurst;

static PSMuralCapa muralCapas[PS_MURAL_MAX];
static PSParticula muralParticulas[PS_PART_MAX];
static PSBurst muralBurst[PS_BURST_MAX];
static GLuint muralTexturas[PS_MURAL_MAX];
static float muralFade[PS_MURAL_MAX];
static int muralN;
// Cartao "continuar" de cada perfil: calculado UMA vez por abertura (ou quando a
// lista de perfis muda), nunca por quadro.
typedef struct {
  int tem;
  PerfilCont c;
  char meta[96];       // "T2 · E5 · 23 min" / "Filme · 47 min", ja traduzido
  GLuint tex;          // so e consultada no update
} PSCont;
static PSCont contCard[CONTA_PERFIL_MAX];
static int contQuer = 1;   // ultimo valor de ajustes_ps_continuar() visto por contAtualizar
static int contN = -1;
static int muralPartN;
static int muralBurstN;
#ifdef NV_PERFILSEL_TEST
static int muralBurstDesenhado;
#endif
static unsigned muralRevisao;
static float muralTempo;
static float muralBurstTempo;
static float muralCardW, muralCardH;
static float muralPressao;
static int muralAutoCompacto;
static float muralLuz[6]; /* cor atual RGB + vizinho RGB */
static float muralLuzAlvo[6];
static float muralLuzAlvoAnterior[6];
static float muralLuzInicio[6];
static float muralLuzTempo;

// --- PIN ---------------------------------------------------------------------
//
// Teclado 3x4, na ordem do telefone. O que havia aqui era 5 colunas com 12
// teclas: as duas ultimas (apagar e OK) sobravam sozinhas numa terceira linha
// encostada a esquerda, e o olho procurava o OK no canto errado toda vez.
// #289: profile PINs are ALWAYS 4 digits (PROFILE_PIN_LENGTH in the official
// web app, which also creates them), so the 4th digit verifies by itself and
// the OK key is gone. Bottom row is the phone's: blank, 0, delete.
#define PS_PIN_MAX       8
#define PS_PIN_LEN       4
#define PS_TECLA        96.0f
#define PS_TECLA_GAP    18.0f
#ifdef NV_TPK_NUVIO_HOME
// CLONE-01 parity with components-04.css .profile-pin-key/.profile-pin-keypad:
// keys are min(5.21vw,100px) x min(3.65vw,70px) with a min(.73vw,14px) gap, a
// min(.63vw,12px) radius and a 36px label (TXT_HEADLINE, 38px, is the closest
// native style). The native pad was 96x96 with an 18px gap and pill keys.
#undef PS_TECLA
#undef PS_TECLA_GAP
#define PS_TECLA        100.0f
#define PS_TECLA_ALT     70.0f
#define PS_TECLA_GAP     14.0f
#define PS_TECLA_RAIO   (12.0f / PS_TECLA_ALT)
#define PS_TECLA_TXT    TXT_HEADLINE
#else
#define PS_TECLA_ALT    PS_TECLA
#define PS_TECLA_RAIO   NV_RAIO_PILL
#define PS_TECLA_TXT    TXT_TITULO3
#endif
#define PS_TECLA_COLS       3
#define PS_TECLA_LINS       4
#define PS_PIN_VAZIO        9   // no key: focus never lands here
#define PS_PIN_ZERO        10
#define PS_PIN_APAGAR      11
#ifdef NV_TPK_NUVIO_HOME
// CLONE-01 parity with the official PIN overlay. components-04.css builds a
// 3-column grid from the DOM order 1-9, delete, 0, and
// `.profile-pin-key:last-child { grid-column: 2 }` pins 0 to the middle, so the
// official bottom row is delete, 0, empty. The native phone order (blank, 0,
// delete, #289) stays for Legacy builds.
#undef PS_PIN_VAZIO
#undef PS_PIN_ZERO
#undef PS_PIN_APAGAR
#define PS_PIN_APAGAR       9
#define PS_PIN_ZERO        10
#define PS_PIN_VAZIO       11
#endif
#define PS_PIN_INICIO       4   // "5", the middle of the pad
#define PS_PONTO        22.0f    // diametro do ponto que mascara um digito
#define PS_PONTO_PASSO  40.0f
#ifdef NV_TPK_NUVIO_HOME
#define CLONE01_PIN_CURSOR_W 4.0f
#define CLONE01_PIN_CURSOR_H 80.0f
#define CLONE01_PIN_BOX_N 4
#define CLONE01_PIN_BOX_W 236.0f
#define CLONE01_PIN_BOX_H 236.0f
#define CLONE01_PIN_BOX_GAP 28.0f
#define CLONE01_PIN_BOX_RADIUS (4.0f / CLONE01_PIN_BOX_H)
#define CLONE01_PIN_BOX_BORDER 2.0f
#define CLONE01_PIN_BOX_ACTIVE_BORDER 4.0f
#define CLONE01_PIN_BOX_TOP 84.0f
#define CLONE01_PIN_SUPPORT_TOP 52.0f
#define CLONE01_PIN_KEYPAD_TOP 32.0f
#define CLONE01_PIN_FORGOT_TOP 20.0f
#define CLONE01_PIN_BACK_TOP 28.0f
// .profile-pin-toast (components-04.css:160-174): a screen-level fixed pill
// centered 34px from the bottom, 14px/24px padding, 1px 14%-white ring on
// 78% black. setPinActionMessage expires it after 2600ms (Methods-05:344-359).
#define CLONE01_PIN_TOAST_BOTTOM 34.0f
#define CLONE01_PIN_TOAST_PAD_X  24.0f
#define CLONE01_PIN_TOAST_PAD_Y  14.0f
#define CLONE01_PIN_TOAST_MS     2600
static float clone01PinBoxRowW(void) {
  return CLONE01_PIN_BOX_N * CLONE01_PIN_BOX_W
       + (CLONE01_PIN_BOX_N - 1) * CLONE01_PIN_BOX_GAP;
}
static float clone01PinBoxX(float indice) {
  return (NV_TELA_W - clone01PinBoxRowW()) * 0.5f
       + indice * (CLONE01_PIN_BOX_W + CLONE01_PIN_BOX_GAP);
}
static int clone01PinBoxAtiva(int indice, size_t n, int erro, int verificando) {
  return !erro && !verificando && n < PS_PIN_LEN && indice == (int)n;
}
static float clone01PinBoxBorda(int indice, size_t n, int erro, int verificando) {
  return (erro || (int)indice == (int)n && n < PS_PIN_LEN && !verificando)
       ? CLONE01_PIN_BOX_ACTIVE_BORDER : CLONE01_PIN_BOX_BORDER;
}
static float clone01PinCursorAlpha(void) {
  float fase = (float)(SDL_GetTicks() % 520u) / 520.0f;
  float t = 0.5f - 0.5f * cosf(fase * 6.2831853f);
  return 0.25f + 0.75f * t;
}
static int clone01PinCursorVisivel(size_t n, int erro, int verificando) {
  return n < PS_PIN_LEN && !erro && !verificando;
}
static float clone01PinCursorX(float px, size_t indice) {
  return px + (float)indice * PS_PONTO_PASSO + (PS_PONTO - CLONE01_PIN_CURSOR_W) * 0.5f;
}
#endif

static int foco;
static int concluido, sair, repetir;
// PREPARANDO A HOME DO PERFIL ESCOLHIDO. A escolha ja foi feita (concluido), mas
// a tela fica de pe com o indicador girando no cartao escolhido enquanto app.c
// monta a home nova por tras. Ver perfilsel_preparar.
static int preparando;
static int pinDe = -1;
#ifdef NV_TOUCH_UI
static float psToqueX, psToqueMaximo, psToquePasso;
static int psToqueLivre;
static GfxRect psToqueRegiao;
static int psToqueRolar(const PonteiroRolagem *e) {
  if (e->fase == PONT_ROL_INICIO) {
    if (e->eixoY || preparando || pinDe >= 0 || psToqueMaximo <= 0.0f || e->x < psToqueRegiao.x || e->x >= psToqueRegiao.x + psToqueRegiao.w || e->y < psToqueRegiao.y || e->y >= psToqueRegiao.y + psToqueRegiao.h) return 0;
    psToqueLivre = 1; return 1;
  }
  if (e->fase == PONT_ROL_MOVER || e->fase == PONT_ROL_INERCIA) {
    float antes = psToqueX;
    psToqueX = anim_clamp(psToqueX - e->delta, 0.0f, psToqueMaximo);
    return fabsf(psToqueX - antes) > 0.001f;
  }
  return 1;
}
#endif
static Uint32 preparandoDesde;
static float animFoco[CONTA_PERFIL_MAX];
static float animEntrada;        // 0..1: a tela sobe e aparece uma vez so
static float animPin;            // 0..1: o veu e o teclado do PIN

// Estado do PIN: -1 = nenhum perfil pedindo PIN.
static char pin[PS_PIN_MAX + 1];
static int pinFoco;              // indice na grade 3x4; ver PS_PIN_*
static int pinErrado, pinRede;
static float pinTremor;          // s left of the wrong-PIN shake (#289)
static pthread_t fioPin;
static int verificando;
static _Atomic int resultadoPin; // 0 pendente, 1 ok, -1 PIN incorreto, -2 rede
static _Atomic unsigned pinGeracao;
#ifdef NV_TPK_NUVIO_HOME
typedef struct { unsigned geracao; int slot, indice; char valor[PS_PIN_MAX + 1]; char pinAtual[PS_PIN_MAX + 1]; } PinTarefa;
#else
typedef struct { unsigned geracao; int slot, indice; char valor[PS_PIN_MAX + 1]; } PinTarefa;
#endif
#ifdef NV_TPK_NUVIO_HOME
// Error motion follows the keyframes in components-04.css.
#define PS_PIN_TREMOR_NUVIO 0.26f
static float clone01PinTremorX(float restante) {
  static const float tempo[] = { 0.0f, 0.18f, 0.36f, 0.54f, 0.72f, 0.88f, 1.0f };
  static const float x[] = { 0.0f, -22.0f, 18.0f, -14.0f, 10.0f, -6.0f, 0.0f };
  if (restante <= 0.0f || restante >= PS_PIN_TREMOR_NUVIO) return 0.0f;
  float t = 1.0f - restante / PS_PIN_TREMOR_NUVIO;
  for (size_t i = 1; i < sizeof tempo / sizeof tempo[0]; ++i) {
    if (t <= tempo[i]) {
      float f = (t - tempo[i - 1]) / (tempo[i] - tempo[i - 1]);
      float suave = f * f * (3.0f - 2.0f * f);
      return x[i - 1] + (x[i] - x[i - 1]) * suave;
    }
  }
  return 0.0f;
}
static int cloneEditorAberto;
static int cloneEditorSlot = -1;
static int cloneEditorIndice;
static Clone01EditorFocus cloneEditorFoco = { CLONE01_EDITOR_NAME, 0 };
static Clone01EditorLayout cloneEditorLayout = {
  0, 0, 0, 1, 0, 0, 4, 3, 0, -1
};
static char cloneEditorNome[64];
// 10.9 create route (Methods-07:137-140 "profileId === 'add'" ->
// openCreateEditor): the same shell opens in create mode over the Add
// Profile card.  The persistence RPC (perfis_criar, perfis.c) runs in a
// thread with the same in-flight/geracao contract as the PIN saves.
static int cloneEditorCriar;               // 0 = edit, 1 = create
static ContaPerfil cloneEditorMolde;       // preview card for create mode
static int criarGravando;                  // official submitEditor await
static pthread_mutex_t criarTrava = PTHREAD_MUTEX_INITIALIZER;
static _Atomic unsigned criarGeracao;
static _Atomic int resultadoCriar;         // 0 none, 1 created, -1 failed
static pthread_t fioCriar;
static char cloneEditorErro[128];          // the refusal the overlay shows
// 10.15 editor copy-source draft (official editorState.copySourceProfileId /
// copyProviderCredentials, create mode only): chosen in the copy dialog and
// applied right after the create RPC accepts (Methods-06:292-311).
static int cloneEditorCopiaFonte;          // source profile_index, 0 = fresh
static int cloneEditorCopiaCred;           // copy missing API keys too
static void cloneCopiaAbrirSetup(void);    // defined with the copy dialog
// 10.10 Profile Options dialog state (see the block near cloneEditorAbrir).
static int cloneOpcoesAberto;
static int cloneOpcoesSlot = -1;   // slot whose card was held
static int cloneOpcoesIndice;      // profile_index of that card (official focus key)
static int cloneOpcoesFoco;        // action row; 0 = Edit (the only action)
#define CLONE01_OPCOES_LINHAS_MAX 8
static float cloneOpcoesAbertura;  // 0..1 panel/backdrop enter (150ms)
static float cloneOpcoesFocoAnim[CLONE01_OPCOES_LINHAS_MAX];  // per-row focus
// 10.15 Delete / Copy Settings / result-notice state (dialogs below the
// Options block; declared here so perfilsel_iniciar resets them with the rest).
static int cloneApagarAberto, cloneApagarIndice, cloneApagarGravando;
static float cloneApagarAbertura, cloneApagarFocoAnim;
static _Atomic int resultadoApagar;
static _Atomic unsigned apagarGeracao;
static pthread_t fioApagarT;
typedef struct { unsigned geracao; uint64_t sessao; int indice; } ApagarTarefa;
static int cloneAvisoAberto, cloneAvisoAlvo;
static float cloneAvisoAbertura;
static char cloneAvisoTitulo[96], cloneAvisoSubtitulo[192];
#define CLONE01_COPIA_MAX 16
static int cloneCopiaAberto, cloneCopiaSetup, cloneCopiaAlvo, cloneCopiaFonte;
static int cloneCopiaCred, cloneCopiaFoco, cloneCopiaGravando;
static float cloneCopiaAbertura;
static float cloneCopiaFocoAnim[CLONE01_COPIA_MAX];
static _Atomic int resultadoCopia;
static _Atomic unsigned copiaGeracao;
static pthread_t fioCopiaT;
typedef struct {
  unsigned geracao; uint64_t sessao; int origem, destino, cred;
} CopiaTarefa;

// 10.11 remote long-Enter: the official PROFILE_HOLD_DELAY_MS
// (profileSelectionScreen.js:84).  This timer belongs to the remote Enter
// key only: 1.4.9 activates a profile by pointer/touch CLICK
// (Methods-03 bindEvents: card click -> activateFocusedNode), so the native
// pointer layer keeps its ordinary click and registers no hold target.
#define CLONE01_HOLD_MS 650
static Uint32 psOkDesde;           // RETURN held on a card (0 = desarmado)
static int psOkSlot = -1;          // card the hold started on
static int psOkTentou;             // the once-per-press timer already fired
static Uint32 psLeitura;           // `agora` of the last atualizar cycle
static int psOpcoesSuprimir;       // Enter of the press that opened the
                                   // Options dialog is still down (official
                                   // NuvioDialog _enterSuppressed)

// 10.12 Set PIN state (official pinOverlayState type "set"): the two-entry
// create/confirm flow runs on the same overlay the unlock verify uses.
// pinSetEtapa: 0 = not a set overlay (Legacy unlock/verify flow), 1 = create
// (official pinEntryStage "create"), 2 = confirm ("confirm").
static int pinSetEtapa;
static char pinRascunho[PS_PIN_MAX + 1];   // official pinDraftValue
static int pinGravando;                    // official isPinOperationInProgress
static char pinAvisoOk[128];               // official pinActionMessage (toast)
static Uint32 pinAvisoOkAte;               // frame-clock expiry, +2600ms
// The save that Back cancelled while its RPC was still running: its identity
// is kept so a late SUCCESS can still raise the official toast (Methods-06
// run to the end after the await); the answer crosses to the UI thread only
// through the atomic below.
static unsigned pinAtrasadoGeracao;
static int pinAtrasadoSlot = -1;           // -1 = no cancelled save pending
static _Atomic int resultadoPinAtrasado;

// 10.13 Change PIN state (official pinOverlayState type "verify-change"):
// pinMudar marks the current-PIN stage running on the plain verify overlay;
// pinAtualTela carries the verified current PIN from that stage into the
// save RPC, and is wiped on every close. 10.14 Remove PIN (type
// "verify-remove") shares the same overlay through pinRemover: the typed
// current PIN is the whole request there, so nothing is carried.
static int pinMudar;
static int pinRemover;
// 10.15 verify-delete rides the plain verify path like verify-change
// (fioVerificar): a correct PIN unlocks nothing, it opens the delete
// confirmation instead (Methods-06:97-105).
static int pinApagar;
static char pinAtualTela[PS_PIN_MAX + 1];

// The PIN overlay's support line copy, in official priority order: an
// operation state first (Verifying during the unlock check and any
// single-entry operation, Saving during the two-entry save RPC), then the
// error slots, then the per-stage support text.
static const char *clone01PinSuporteLinha(void) {
  if (verificando) return clone01PinVerificando();
  if (pinGravando) return pinRemover ? clone01PinVerificando() : clone01PinGravando();
  if (pinRede) return pinSetEtapa ? clone01PinFalhaGravar() : clone01PinFalha();
  if (pinErrado) return pinMudar || pinRemover || pinApagar ? clone01PinErroAtual() : pinSetEtapa == 0 ? clone01PinErro() : pinSetEtapa == 1 ? clone01PinDivergente() : clone01PinFalhaGravar();
  if (pinMudar) return clone01PinSuporteMudar();
  if (pinRemover) return clone01PinSuporteRemover();
  if (pinApagar) return clone01PinSuporteApagar();
  if (pinSetEtapa == 2) return clone01PinSuporteConfirmar();
  if (pinSetEtapa == 1) return clone01PinSuporteCriar();
  return clone01PinSuporte();
}

// The segurar.h #387 property at the official 650ms: measured against the
// frame clock taken just after the event poll (the `agora` app.c hands
// perfilsel_atualizar — the same instant segurar_quadro records), a queued-
// but-unread KEYUP cannot fake a short press, and a real hold fires while
// the key is still down.  Signed compare survives the Uint32 wraparound.
static int clone01SeguroVenceu(Uint32 agora, Uint32 desde) {
  if (!desde) return 0;
  return (Sint32)(agora - desde) >= (Sint32)CLONE01_HOLD_MS;
}

// Official decide-at-release rule (Methods-05 completePendingProfileHold):
// 1 opens the Profile Options dialog; 0 is the short release that activates
// the profile.  `venceu` carries the per-frame verdict (the hold already
// crossed the threshold at the last event read); `duracaoMs` the raw press
// duration measured at the release — the official keyDownDurationMs, the
// same shape as avisos soltarOk.
static int clone01SoltarVeredito(int venceu, Uint32 duracaoMs) {
  return venceu || duracaoMs >= CLONE01_HOLD_MS;
}

// Methods-07 keydown arming (activate-focused-node.js:255): a hold starts
// only when !event.repeat && !hasPendingProfileHold(currentProfileCard).
// Firmware that repeats a held key as separate repeat=0 KEYDOWNs must not
// restart the clock for the same focused card — a real hold would never
// cross 650ms; a newly focused card replaces the pending target.  The card
// bounds live at the call site (the official arm runs only for a real
// card), so tests can drive this without profile fixtures.
static void psArmarOk(int repetido, int focoNovo, Uint32 agora) {
  if (repetido || focoNovo < 0) return;
  if (psOkDesde && psOkSlot == focoNovo) return;
  psOkDesde = agora ? agora : 1;  // 0 = desarmado
  psOkSlot = focoNovo;
  psOkTentou = 0;
}
#endif

static unsigned muralSorteio(unsigned *estado) {
  *estado = *estado * 1664525u + 1013904223u;
  return *estado;
}

// O mural pede uma largura única, baseada no plano maior (1.22x), pelo mesmo
// caminho do poster da Home. Isso permite reaproveitar o item existente do
// tex_cache; o draw nunca promove nem decodifica uma capa.
static float muralPedidoLargura(void) { return muralCardW * 1.22f; }

static void muralConfigurar(void) {
  const char *v = getenv("NUVIO_PERFILSEL_VARIANTE");
  const char *e = getenv("NUVIO_PERFILSEL_EFEITOS");
  int varianteB = v && (!strcmp(v, "B") || !strcmp(v, "b") || !strcmp(v, "240"));
  int compacto = e && (!strcmp(e, "compacto") || !strcmp(e, "20"));
  muralCardW = varianteB ? PS_MURAL_CARD_W_B : PS_MURAL_CARD_W_A;
  muralCardH = varianteB ? PS_MURAL_CARD_H_B : PS_MURAL_CARD_H_A;
  muralPartN = compacto ? 20 : PS_PART_MAX;
  muralBurstN = compacto ? 18 : PS_BURST_MAX;
  muralAutoCompacto = compacto;
}

static int muralTemUrl(const char *url) {
  int i;
  for (i = 0; i < muralN; i++)
    if (!strcmp(muralCapas[i].url, url)) return 1;
  return 0;
}

static int corDe(const char *hex, float *r, float *g, float *b);
static void corLegivel(float *r, float *g, float *b);

static void muralRecriar(void) {
  unsigned rev = cat_revisao();
  PSMuralCapa anteriores[PS_MURAL_MAX];
  float fades[PS_MURAL_MAX];
  int anteriorN = muralN, total, i, mesmoConjunto;
  if (muralRevisao == rev) return;
  memcpy(anteriores, muralCapas, sizeof anteriores);
  memcpy(fades, muralFade, sizeof fades);
  muralRevisao = rev;
  muralN = 0;
  memset(muralTexturas, 0, sizeof muralTexturas);
  memset(muralFade, 0, sizeof muralFade);
  total = cat_n();
  for (i = 0; i < total && muralN < PS_MURAL_MAX; i++) {
    const CatItem *item = cat_item(i);
    if (!item || !item->poster[0] || muralTemUrl(item->poster)) continue;
    snprintf(muralCapas[muralN].url, sizeof muralCapas[muralN].url, "%s",
             item->poster);
    muralCapas[muralN].fase = (float)muralN * 0.83f;
    { int j;
      for (j = 0; j < anteriorN; j++) {
        if (!strcmp(anteriores[j].url, muralCapas[muralN].url)) {
          muralCapas[muralN].fase = anteriores[j].fase;
          muralFade[muralN] = fades[j];
          break;
        }
      }
    }
    muralN++;
  }
  mesmoConjunto = muralN == anteriorN;
  if (mesmoConjunto) {
    for (i = 0; i < muralN; i++) {
      int j, achou = 0;
      for (j = 0; j < anteriorN; j++)
        if (!strcmp(muralCapas[i].url, anteriores[j].url)) { achou = 1; break; }
      if (!achou) { mesmoConjunto = 0; break; }
    }
  }
  if (!mesmoConjunto) {
    cachearte_limpar_referencias_grupo(NV_CACHE_ARTE_GRUPO_PERFIL);
    for (i = 0; i < muralN; i++) {
      // Reter a variante realmente solicitada, incluindo escala/qualidade.
      // O mural integra o conjunto essencial mesmo fora desta tela.
      tex_cache_marcar_larg(NV_CACHE_ARTE_GRUPO_PERFIL, muralCapas[i].url,
                           muralPedidoLargura(), 1, 0);
    }
  }
}

static void muralAtualizarAlvosLuz(void) {
  int m = perfis_n();
  int idx = foco >= 0 && foco < m ? foco : 0;
  int vizinho = m > 1 ? (idx + 1) % m : idx;
  const ContaPerfil *p = m > 0 ? perfis_item(idx) : NULL;
  const ContaPerfil *q = m > 0 ? perfis_item(vizinho) : NULL;
  float cr = 0.43f, cg = 0.18f, cb = 0.92f;
  float vr = cr, vg = cg, vb = cb;
  if (p && corDe(p->corHex, &cr, &cg, &cb)) corLegivel(&cr, &cg, &cb);
  if (q && corDe(q->corHex, &vr, &vg, &vb)) corLegivel(&vr, &vg, &vb);
  muralLuzAlvo[0] = cr; muralLuzAlvo[1] = cg; muralLuzAlvo[2] = cb;
  muralLuzAlvo[3] = vr; muralLuzAlvo[4] = vg; muralLuzAlvo[5] = vb;
}

static void muralParticulasIniciar(void) {
  unsigned estado = 0x1c7a3d29u;
  int i;
  for (i = 0; i < muralPartN; i++) {
    unsigned r = muralSorteio(&estado);
    muralParticulas[i].x = (float)(r % 1920u);
    muralParticulas[i].y = 96.0f + (float)((r >> 8) % 846u);
    muralParticulas[i].profundidade = 0.34f + (float)((r >> 16) % 67u) * 0.01f;
    muralParticulas[i].velocidade = 9.0f + muralParticulas[i].profundidade * 25.0f;
    muralParticulas[i].tamanho = 2.2f + muralParticulas[i].profundidade * 4.8f;
    muralParticulas[i].fase = (float)(r % 1000u) * 0.001f;
    muralParticulas[i].orbita = 18.0f + (float)((r >> 20) % 72u);
    muralParticulas[i].angular = 0.18f + muralParticulas[i].profundidade * 0.24f;
    muralParticulas[i].cor = (int)((r >> 27) % 4u);
  }
}

static void muralBurstIniciar(void) {
  unsigned estado = 0x7d4a12c3u;
  int i;
  for (i = 0; i < muralBurstN; i++) {
    unsigned r = muralSorteio(&estado);
    float angulo = (float)i * 6.2831853f / (float)muralBurstN
                 + (float)(r % 100u) * 0.0062831853f;
    float velocidade = 150.0f + (float)((r >> 8) % 190u);
    muralBurst[i].x = NV_TELA_W * 0.5f + cosf(angulo) * 8.0f;
    muralBurst[i].y = 332.0f + sinf(angulo) * 8.0f;
    muralBurst[i].vx = cosf(angulo) * velocidade;
    muralBurst[i].vy = sinf(angulo) * velocidade * 0.68f;
    muralBurst[i].tamanho = 3.0f + (float)((r >> 20) % 4u);
    muralBurst[i].cor = (float)((r >> 26) % 4u);
  }
}

static void muralParticulaCor(int cor, float *r, float *g, float *b) {
  static const float paleta[][3] = {
    { 0.43f, 0.18f, 0.92f }, // violeta profundo
    { 0.68f, 0.30f, 1.00f }, // ametista
    { 0.86f, 0.43f, 1.00f }, // lilas
    { 0.31f, 0.12f, 0.66f }  // anil
  };
  *r = paleta[cor & 3][0];
  *g = paleta[cor & 3][1];
  *b = paleta[cor & 3][2];
}

static void muralDesenharParticulas(float alfa, int reduzida) {
  int i;
  for (i = 0; i < muralPartN; i++) {
    const PSParticula *p = &muralParticulas[i];
    float t = reduzida ? 0.0f : muralTempo;
    float angulo = p->fase * 6.2831853f + t * p->angular;
    float ciclo = NV_TELA_W + p->orbita * 2.0f;
    float deriva = fmodf(p->velocidade * t, ciclo);
    float x = p->x + deriva - p->orbita;
    float y;
    float campo;
    float r, g, b;
    x += cosf(angulo) * p->orbita;
    y = p->y + sinf(angulo * 0.91f) * p->orbita * 0.72f
            + cosf(t * 0.24f + p->fase * 6.2831853f) * 18.0f;
    while (x < -p->orbita) x += ciclo;
    while (x > NV_TELA_W + p->orbita) x -= ciclo;
    // O campo continua presente sobre as capas, mas se afasta do scrim onde
    // vivem titulo, subtitulo e avatares para o texto continuar dominante.
    campo = 1.0f;
    if (fabsf(x - NV_TELA_W * 0.5f) < 500.0f && y > 112.0f && y < 714.0f)
      campo = 0.30f;
    muralParticulaCor(p->cor, &r, &g, &b);
    // O rastro acompanha a curva orbital com uma ponta mais baixa; continua
    // vetorial e barato, sem blur, textura ou render target.
    {
      float rastro = 22.0f + p->profundidade * 42.0f;
      float inicio = x - rastro;
      float curva = y + sinf(angulo - 0.55f) * p->orbita * 0.18f;
      while (inicio < -rastro) inicio += ciclo;
      gfx_cor((GfxRect){ inicio, curva, rastro, 1.2f + p->profundidade * 1.8f },
              0.28f, r, g, b, alfa * campo * (0.12f + p->profundidade * 0.10f));
    }
    // Um halo so, amplo e translucido, da profundidade sem transformar o
    // campo em manchas. O nucleo permanece uma forma pequena e nitida.
    gfx_cor((GfxRect){ x - p->tamanho * 0.85f, y - p->tamanho * 0.85f,
                       p->tamanho * 1.7f, p->tamanho * 1.7f },
            0.46f, r, g, b, alfa * campo * (0.06f + p->profundidade * 0.08f));
    gfx_cor((GfxRect){ x, y, p->tamanho, p->tamanho * 0.68f },
            0.38f, r, g, b, alfa * campo * (0.42f + p->profundidade * 0.30f));
  }
}

static void muralDesenharBurst(float alfa, int reduzida) {
  float t = reduzida ? 0.0f : muralBurstTempo;
  int i;
  if (!reduzida && t > 2.6f) return;
  if (t > 2.6f) t = 2.6f;
  for (i = 0; i < muralBurstN; i++) {
    const PSBurst *p = &muralBurst[i];
    float x = p->x + p->vx * t;
    float y = p->y + p->vy * t + 42.0f * t * t;
    float r, g, b;
    float fade = reduzida ? 0.58f : 1.0f - t / 2.6f;
    muralParticulaCor((int)p->cor, &r, &g, &b);
    if (x < -24.0f || x > NV_TELA_W + 24.0f || y < -24.0f || y > NV_TELA_H + 24.0f)
      continue;
    // Boom curto, vetorial e sem FBO: halo leve mais nucleo nitido. Depois de
    // 2.6 s some para o campo orbital assumir a tela.
    gfx_cor((GfxRect){ x - p->tamanho * 0.95f, y - p->tamanho * 0.95f,
                       p->tamanho * 1.9f, p->tamanho * 1.9f },
            0.46f, r, g, b, alfa * fade * 0.13f);
    gfx_cor((GfxRect){ x, y, p->tamanho, p->tamanho * 0.74f },
            0.38f, r, g, b, alfa * fade * 0.84f);
  }
}

// `escala` e `veloc` dao a PROFUNDIDADE: a faixa de baixo e maior, mais
// clara e anda mais rapido (perto), a de cima e menor, mais apagada e lenta
// (longe). Sem isso as tres faixas liam como um papel de parede plano —
// "dar mais o impacto de espaco" (dono, 21/09/2026).
static void muralDesenharFaixa(float alfa, int reduzida, float y, int sentido,
                               float desvio, float escala, float veloc) {
  float cw = muralCardW * escala, ch = muralCardH * escala;
  float passo = cw + PS_MURAL_GAP * escala;
  float ciclo = passo * (float)muralN;
  float deslocamento = fmodf((reduzida ? 0.0f : muralTempo * veloc) + desvio, ciclo);
  int i;
  // As duas faixas repetem as MESMAS capas, em sentidos opostos. O limite
  // fixo cobre 1920 sem criar um vetor novo ou pedir outro item ao catalogo.
  for (i = -2; i < 16; i++) {
    int pos = i % muralN;
    float x, yy;
    GLuint tex;
    GfxRect card;
    if (pos < 0) pos += muralN;
    x = sentido > 0 ? (float)i * passo - deslocamento
                    : NV_TELA_W - (float)(i + 1) * passo + deslocamento;
    if (x > NV_TELA_W + cw || x < -cw) continue;
    yy = y + sinf(muralTempo * 0.45f + muralCapas[pos].fase) * 3.0f * escala;
    tex = muralTexturas[pos];
    if (!tex || muralFade[pos] <= 0.001f) continue;
    card = (GfxRect){ x, yy, cw, ch };
    gfx_tex_aspect_atual = tex_aspecto(muralCapas[pos].url);
    // O SDF do GFX_CARD recorta os quatro cantos sem uma textura ou mascara
    // extra. O raio acompanha o brilho/sombra para nao deixar quinas vivas.
    // O brilho da capa e o `alfa` da faixa: quem chama decide quao perto ela
    // esta (era 0,52 fixo, e a tela inteira lia como apagada).
    gfx_rect(card, tex, GFX_CARD, 0, 0, 0, PS_MURAL_RAIO, 1, 1, 1,
             alfa * muralFade[pos]);
    gfx_tex_aspect_atual = 0;
  }
}

static void muralDesenharCapas(float alfa, int reduzida) {
  if (muralN <= 0) return;
  // Tres planos, do fundo para a frente: capas menores, apagadas e lentas
  // atras; maiores, claras e rapidas na frente. As tres passagens repetem as
  // mesmas capas com desvios diferentes para nao empilharem em colunas.
  muralDesenharFaixa(alfa * 0.55f, reduzida,  64.0f,  1,   0.0f, 0.78f, 13.0f);
  // O plano do meio passa por tras dos avatares: fica o mais apagado, para o
  // nome e o disco continuarem sendo a primeira coisa que o olho encontra.
  muralDesenharFaixa(alfa * 0.30f, reduzida,
                     64.0f + muralCardH * 0.78f + 74.0f,
                     -1, 118.0f, 1.00f, 20.0f);
  muralDesenharFaixa(alfa * 0.92f, reduzida,
                     NV_TELA_H - muralCardH * 1.22f - 15.0f,
                     1, 244.0f, 1.22f, 31.0f);
}

// LUZ AMBIENTE E PROFUNDIDADE por cima das capas e por baixo de tudo o mais:
// dois brilhos difusos na cor dos perfis (o em foco a esquerda do centro, o
// vizinho a direita) tingem o mural — "mais colorido" — e as duas rampas
// escuras no topo e na base fazem as capas sumirem para o preto nas bordas,
// que e o que da a sensacao de espaco em vez de papel de parede.
static void muralDesenharLuz(float alfa) {
  float cr = muralLuz[0], cg = muralLuz[1], cb = muralLuz[2];
  float vr = muralLuz[3], vg = muralLuz[4], vb = muralLuz[5];
  { GfxRect a = { -380.0f, 120.0f, 1500.0f, 1500.0f };
    GfxRect b = {  800.0f, -520.0f, 1500.0f, 1500.0f };
    gfx_rect(a, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, cr, cg, cb, 0.55f * alfa);
    gfx_rect(b, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, vr, vg, vb, 0.38f * alfa); }
  { GfxRect topo = { 0, 0, NV_TELA_W, 250.0f };
    GfxRect base = { 0, NV_TELA_H - 230.0f, NV_TELA_W, 230.0f };
    gfx_rect(topo, 0, GFX_VEU_TOPO,  0, 0, 0, 0, 0, 0, 0, 0.90f * alfa);
    gfx_rect(base, 0, GFX_VEU_BAIXO, 0, 0, 0, 0, 0, 0, 0, 0.90f * alfa); }
  // Sem mancha escura no meio: o dono tirou ("tira esse overlay em volta dos
  // perfis", 21/09/2026). A sombra do titulo e o disco cheio do avatar ja
  // garantem a leitura sobre as capas.
}

static void muralDesenhar(float alfa, int reduzida) {
#ifdef NV_PERFILSEL_TEST
  muralBurstDesenhado = 0;
#endif
  muralDesenharCapas(alfa, reduzida);
  muralDesenharLuz(alfa);
  // As particulas ficam acima do mural e abaixo do texto/avatares, para que
  // o preto continue imersivo mesmo quando os posters estao em movimento.
  muralDesenharParticulas(alfa, reduzida);
  if (!reduzida) {
    muralDesenharBurst(alfa, 0);
#ifdef NV_PERFILSEL_TEST
    muralBurstDesenhado = 1;
#endif
  }
}

static int corDe(const char *hex, float *r, float *g, float *b) {
  unsigned v = 0;
  if (!hex || hex[0] != '#' || strlen(hex) < 7) return 0;
  if (sscanf(hex + 1, "%6x", &v) != 1) return 0;
  *r = ((v >> 16) & 255) / 255.0f;
  *g = ((v >> 8) & 255) / 255.0f;
  *b = (v & 255) / 255.0f;
  return 1;
}

// A cor da conta pode vir escura demais para ser vista contra o #0D0D0D do
// fundo (MEDIDO: ha perfis com #1A1A1A no servidor). Sem um piso de
// luminancia, o avatar desses perfis some e a tela mostra um buraco no lugar
// da pessoa. Clareia proporcionalmente, preservando o matiz.
static void corLegivel(float *r, float *g, float *b) {
  float lum = 0.2126f * *r + 0.7152f * *g + 0.0722f * *b;
  if (lum >= 0.16f) return;
  { float k = lum > 0.001f ? 0.16f / lum : 0.0f;
    if (k > 6.0f) k = 6.0f;
    *r = anim_clamp(*r * k + 0.10f, 0.0f, 1.0f);
    *g = anim_clamp(*g * k + 0.10f, 0.0f, 1.0f);
    *b = anim_clamp(*b * k + 0.10f, 0.0f, 1.0f); }
}

// Primeiro CARACTERE, nao primeiro byte: "Álvaro" tem dois bytes na primeira
// letra e cortar no byte produz um glifo invalido.
static void inicialDe(const char *nome, char *dst, size_t tam) {
  size_t z = 1;
  if (tam < 5) { if (tam) dst[0] = 0; return; }
  if (!nome || !nome[0]) { dst[0] = '?'; dst[1] = 0; return; }
  while (z < 4 && (nome[z] & 0xc0) == 0x80) z++;
  memcpy(dst, nome, z);
  dst[z] = 0;
}

static float diametro(int m) {
#ifdef NV_TPK_NUVIO_HOME
  // Tamanho fixo oficial; a quantidade so decide o modo compacto
  // (components-03.css:40-92). O cartao "Add Profile" conta na fileira.
  (void)m;
  return clone01Itens(m) >= 5 ? PS_HOME_COMPACTO : PS_HOME_AVATAR;
#else
  float util = NV_TELA_W - 2.0f * NV_MARGEM_X;
  float d;
  if (m <= 0) return PS_AV_MAX;
  d = util / ((float)m + PS_VAO_RAZAO * (float)(m - 1));
  return anim_clamp(d, PS_AV_MIN, PS_AV_MAX);
#endif
}

static float vaoDe(int m, float d) {
#ifdef NV_TPK_NUVIO_HOME
  (void)d;
  return clone01Itens(m) >= 5 ? PS_HOME_VAO_COMPACTO : PS_HOME_VAO;
#else
  float util = NV_TELA_W - 2.0f * NV_MARGEM_X;
  float g = d * PS_VAO_RAZAO;
  if (m <= 1) return g;
  { float sobra = (util - (float)m * d) / (float)(m - 1);
    // Sobrando espaco, o vao se estica ate PS_VAO_RAZAO_MAX; faltando, ele
    // encolhe ate PS_VAO_MIN. E a mesma conta nos dois sentidos.
    float teto = d * PS_VAO_RAZAO_MAX;
    if (sobra > g) g = sobra > teto ? teto : sobra;
    else g = sobra; }
  return g < PS_VAO_MIN ? PS_VAO_MIN : g;
#endif
}

// --- FUNDOS NOVOS (2.0): Filmes, Luz, Projetor (psestilos.h) -----------------
// Keep the selected background when automatic GPU adaptation changes effects.
// psestilos already omits decorative light and extra veils on lighter tiers.
static int modoFundo(void) {
  return ajustes_ps_fundo();
}

static const char *muralUrls[PS_MURAL_MAX];
static void montarCena(PSCena *c, int reduzida) {
  int m = perfis_n(), i;
  const ContaPerfil *p = m > 0 && foco >= 0 && foco < m ? perfis_item(foco) : NULL;
  memcpy(c->luz, muralLuz, sizeof c->luz);
  { float d = diametro(m), vao = vaoDe(m, d), larg = (float)m * d + (float)(m - 1) * vao;
#ifdef NV_TPK_NUVIO_HOME
    float passo = clone01Passo(m);
    float largCasa = (float)clone01Itens(m) * passo - vao;
    float desloca = ((passo - vao) - d) * 0.5f;
    c->xFoco = m > 0 ? (NV_TELA_W - largCasa) * 0.5f + desloca
                       + (float)foco * passo + d * 0.5f
                     : NV_TELA_W * 0.5f;
#else
    c->xFoco = m > 0 ? (NV_TELA_W - larg) * 0.5f + (float)foco * (d + vao) + d * 0.5f
                     : NV_TELA_W * 0.5f;
#endif
    (void)larg; }
  c->perfil = p ? p->indice : 0;
  c->semParede = p ? p->temPin : 1;
  for (i = 0; i < muralN && i < PS_MURAL_MAX; i++) muralUrls[i] = muralCapas[i].url;
  c->mural = muralUrls;
  c->muralN = muralN;
  c->reduzida = reduzida;
  c->parado = pinDe >= 0;
}

// --- CONTINUAR SOB O AVATAR (2.0.3, variante D2) -----------------------------
static void contMontar(PSCont *k) {
  const PerfilCont *c = &k->c;
  char tempo[32];
  int mi = c->restanteMin < 1 ? 1 : c->restanteMin;
  if (mi >= 60) snprintf(tempo, sizeof tempo, i18n("%d h %02d"), mi / 60, mi % 60);
  else snprintf(tempo, sizeof tempo, i18n("%d min"), mi);
  if (c->serie && c->t > 0 && c->e > 0)
    snprintf(k->meta, sizeof k->meta, i18n("T%d \xc2\xb7 E%d \xc2\xb7 %s"), c->t, c->e, tempo);
  else snprintf(k->meta, sizeof k->meta, i18n("Filme \xc2\xb7 %s"), tempo);
}

static void contAtualizar(void) {
  int i, m = perfis_n(), quer = ajustes_ps_continuar();
  // #303: "Continuar na escolha de perfil" desligado = nenhum cartao montado
  // (nem a textura do cartaz pedida). Trocar o ajuste refaz o conjunto.
  if (contN != m || quer != contQuer) {
    memset(contCard, 0, sizeof contCard);
    if (quer) {
      perfilcont_registrar();
      for (i = 0; i < m && i < CONTA_PERFIL_MAX; i++) {
        contCard[i].tem = perfilcont_de(perfis_item(i), &contCard[i].c);
        if (contCard[i].tem) contMontar(&contCard[i]);
      }
    }
    contN = m;
    contQuer = quer;
  }
  // O pedido de textura fica aqui (o desenho so le GLuint). Agora todo perfil
  // com item mostra a capa (apagada), e o cartaz vem do mesmo tex_cache.
  for (i = 0; i < m && i < CONTA_PERFIL_MAX; i++)
    contCard[i].tex = contCard[i].tem && contCard[i].c.poster[0]
      ? tex_obter_larg(contCard[i].c.poster, 108.0f) : 0;
}

// Altura do bloco, para o alvo de toque.
static float contAltura(void) { return PS_CONT_CAPA_H; }

// Desenha o bloco do perfil i centrado em cx, com o topo em yTopo. `f` e o foco
// (0..1): apagado a PS_CONT_APAGADO sem foco, cheio com foco. `larg` e a largura
// da coluna do perfil (diametro + vao), o teto do texto.
static void contDesenhar(int i, float cx, float yTopo, float f, float a, float larg,
                         int nada) {
  const PSCont *k = &contCard[i];
  float af = a * (PS_CONT_APAGADO + (1.0f - PS_CONT_APAGADO) * (f > 1.0f ? 1.0f : f));
  float avail, tw, bw, x, y;
  TxtLinha tit, meta;
  if (af < 0.01f) return;
  if (!k->tem) {
    if (nada) {
      TxtLinha l = txt_linha(TXT_CAPTION, "Nada a continuar", 160, 163, 174, 255);
      txt_desenhar_alpha(l, cx - (float)l.w * 0.5f,
                         yTopo + (PS_CONT_CAPA_H - (float)l.h) * 0.5f, af);
    }
    return;
  }
  avail = larg - PS_CONT_CAPA_W - PS_CONT_GAP - 12.0f;
  if (avail > PS_CONT_TEXTO_MAX) avail = PS_CONT_TEXTO_MAX;
  if (avail < 110.0f) avail = 110.0f;
  tit = txt_linha_corta(TXT_ILHA_NOME, k->c.titulo, 244, 245, 248, 255, avail);
  meta = txt_linha_corta(TXT_CAPTION, k->meta, 190, 193, 202, 255, avail);
  tw = (float)(tit.w > meta.w ? tit.w : meta.w);
  if (tw < 96.0f) tw = 96.0f;
  bw = PS_CONT_CAPA_W + PS_CONT_GAP + tw;
  x = cx - bw * 0.5f;
  { GfxRect capa = { x, yTopo, PS_CONT_CAPA_W, PS_CONT_CAPA_H };
    GfxRect sombra = { x - 14.0f, yTopo - 6.0f, PS_CONT_CAPA_W + 28.0f, PS_CONT_CAPA_H + 28.0f };
    gfx_rect(sombra, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, 0, 0, 0, 0.55f * af);
    if (k->tex) {
      gfx_tex_aspect_atual = tex_aspecto(k->c.poster);
      gfx_card_forcar_cover_atual = 1.0f;
      gfx_rect(capa, k->tex, GFX_CARD, 0.0f, 0.0f, 0.0f, PS_CONT_CAPA_RAIO / PS_CONT_CAPA_H,
               0, 0, 0, af);
      gfx_card_forcar_cover_atual = 0.0f;
      gfx_tex_aspect_atual = 0.0f;
    } else gfx_cor(capa, PS_CONT_CAPA_RAIO / PS_CONT_CAPA_H, NV_COR_ESQUELETO_R,
                   NV_COR_ESQUELETO_G, NV_COR_ESQUELETO_B, af); }
  x += PS_CONT_CAPA_W + PS_CONT_GAP;
  // Texto centrado na vertical da capa, o fio logo abaixo da meta.
  y = yTopo + (PS_CONT_CAPA_H - ((float)tit.h + 4.0f + (float)meta.h + 12.0f + PS_CONT_FIO)) * 0.5f;
  txt_desenhar_alpha(tit, x, y, af);
  y += (float)tit.h + 4.0f;
  txt_desenhar_alpha(meta, x, y, af);
  y += (float)meta.h + 12.0f;
  { float pr = k->c.progresso > 1.0f ? 1.0f : (k->c.progresso < 0.0f ? 0.0f : k->c.progresso);
    gfx_cor((GfxRect){ x, y, tw, PS_CONT_FIO }, 0.5f, 1, 1, 1, 0.22f * af);
    if (pr > 0.0f)
      gfx_cor((GfxRect){ x, y, tw * pr, PS_CONT_FIO }, 0.5f, 1, 1, 1, 0.95f * af); }
}

// --- AMBIENTE DO PERFIL (2.0, variante A) ------------------------------------
//
// Com AJ_PS_FUNDO = 2 o fundo e a arte propria do perfil em foco
// (ContaPerfil.fundoUrl), desfocada e com veu, e a troca de foco e um
// cross-fade de 0,45 s. O desfoque vem de gfx_desfocado (copia 96x54 guardada
// por arte), entao o quadro nao aloca nem refaz nada: so desenha duas texturas.
// #295: a profile WITHOUT background art used to fall back to the poster wall,
// which is exactly the "Filmes" screen — the setting looked broken. The art
// now falls back to the profile's own AVATAR, blurred and enlarged through the
// same gfx_desfocado copy, under a wash of the profile colour; with no avatar
// either, the uncovered part is the "Luz" style (the profile colour as light),
// never the movie wall.
#define PS_AMB_FADE_S  0.45f
#define PS_AMB_VEU     0.55f   // brilho .6 + veu .34 do mockup, num so preto
// A blurred avatar is a saturated colour field, much brighter than a backdrop:
// it gets a darker veil and a wash of the profile colour on top.
#define PS_AMB_VEU_AV  0.62f
#define PS_AMB_COR_AV  0.22f
#define PS_AMB_LARG    480.0f
static int   ambAtual = -1, ambAnt = -1;
static float ambT = 1.0f;                       // 0..1: de ambAnt para ambAtual
static GLuint ambFonte[CONTA_PERFIL_MAX];       // textura nitida (pedida no update)
static int   ambAtualPronto;                    // o desenho conseguiu a copia desfocada

// The image behind profile i: its background art, else its avatar (#295).
static const char *ambUrl(int i) {
  const ContaPerfil *p = i >= 0 && i < CONTA_PERFIL_MAX ? perfis_item(i) : NULL;
  if (!p) return NULL;
  if (p->fundoUrl[0]) return p->fundoUrl;
  if (p->avatarUrl[0]) return p->avatarUrl;
  return NULL;
}
static int ambEhAvatar(int i) {
  const ContaPerfil *p = i >= 0 && i < CONTA_PERFIL_MAX ? perfis_item(i) : NULL;
  return p && !p->fundoUrl[0] && p->avatarUrl[0];
}

static int ambTemUrl(int i) { return ambUrl(i) != NULL; }

// Copia desfocada pronta de um perfil, ou 0 (sem arte, ainda baixando, ou o
// limite de geracoes por quadro do gfx_desfocado).
static GLuint ambDesfocada(int i) {
  const char *u = ambUrl(i);
  if (!u || !ambFonte[i]) return 0;
  return gfx_desfocado(ambFonte[i], u);
}

// One profile's layer: the blurred image, plus the colour wash on an avatar.
static void ambCamada(int i, GLuint t, float alfa) {
  GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
  float r, g, b;
  const ContaPerfil *p = perfis_item(i);
  // A square (or portrait) avatar would be letterboxed by GFX_CARD's contain
  // rule; the ambient must fill the screen, so it is forced to cover.
  gfx_tex_aspect_atual = tex_aspecto(ambUrl(i));
  gfx_card_forcar_cover_atual = ambEhAvatar(i) ? 1.0f : 0.0f;
  gfx_rect(tela, t, GFX_CARD, 0, 0, 0, 0.0f, 1, 1, 1, alfa);
  gfx_card_forcar_cover_atual = 0.0f;
  gfx_tex_aspect_atual = 0;
  if (ambEhAvatar(i) && p && corDe(p->corHex, &r, &g, &b)) {
    corLegivel(&r, &g, &b);
    gfx_cor(tela, 0.0f, r, g, b, PS_AMB_COR_AV * alfa);
  }
}

static void ambTrocar(int novo) {
  if (novo == ambAtual) return;
  ambAnt = ambAtual;
  ambAtual = novo;
  ambT = 0.0f;
}

static void ambAtualizar(float dt, int reduzida) {
  int i, m = perfis_n();
  if (ajustes_ps_fundo() != 2) { ambAtual = ambAnt = -1; ambT = 1.0f; return; }
  // O pedido fica no update, como o do mural: o desenho so consulta GLuint.
  for (i = 0; i < CONTA_PERFIL_MAX; i++) {
    const ContaPerfil *p = i < m ? perfis_item(i) : NULL;
    const char *u = p ? ambUrl(i) : NULL;
    ambFonte[i] = u ? tex_obter_larg_qualquer(u, PS_AMB_LARG) : 0;
  }
  if (ambAtual < 0) { ambAtual = ambAnt = foco; ambT = 1.0f; }
  else ambTrocar(foco);
  if (reduzida) { ambT = 1.0f; return; }
  // O relogio so anda com a arte nova pronta: sem isso o fade gastaria os
  // 0,45 s baixando e a arte entraria de repente no fim.
  if (ambT < 1.0f && (!ambTemUrl(ambAtual) || ambAtualPronto)) {
    ambT += dt / PS_AMB_FADE_S;
    if (ambT > 1.0f) ambT = 1.0f;
  }
}

// Desenha a camada de arte e devolve o quanto dela cobre a tela (0..1), para o
// mural preencher o resto.
static float ambDesenhar(float a) {
  GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
  float te = ambT < 1.0f ? ambT * ambT * (3.0f - 2.0f * ambT) : 1.0f;
  GLuint ta = ambAnt != ambAtual ? ambDesfocada(ambAnt) : 0;
  GLuint tn = ambDesfocada(ambAtual);
  // A anterior fica por baixo, cheia, quando a nova a cobre; se a nova nao tem
  // arte a anterior SAI (e o mural entra no lugar).
  float pa = ta && te < 1.0f ? (tn ? 1.0f : 1.0f - te) : 0.0f;
  float na = tn ? te : 0.0f;
  float cob = 1.0f - (1.0f - pa) * (1.0f - na);
  ambAtualPronto = tn != 0 || !ambTemUrl(ambAtual);
  if (pa > 0.0f) ambCamada(ambAnt, ta, a * pa);
  if (na > 0.0f) ambCamada(ambAtual, tn, a * na);
  if (cob > 0.0f) {
    // The veil follows whichever layer dominates, so the cross-fade between a
    // backdrop and an avatar does not pump in brightness.
    float vAt = ambEhAvatar(ambAtual) ? PS_AMB_VEU_AV : PS_AMB_VEU;
    float vAn = ambEhAvatar(ambAnt) ? PS_AMB_VEU_AV : PS_AMB_VEU;
    float veu = (pa > 0.0f && na > 0.0f) ? vAn + (vAt - vAn) * te
              : (na > 0.0f ? vAt : vAn);
    gfx_cor(tela, 0.0f, 0.0f, 0.0f, 0.0f, veu * a * cob);
  }
  return cob;
}

void perfilsel_iniciar(void) {
  int i;
#ifdef NV_TOUCH_UI
  psToqueX = 0.0f; psToqueLivre = 0;
#endif
  concluido = sair = repetir = 0;
  preparando = 0;
  pinDe = -1;
  pin[0] = 0;
  pinFoco = PS_PIN_INICIO;
  pinErrado = 0;
  pinRede = 0;
  verificando = 0;
#ifdef NV_TPK_NUVIO_HOME
  cloneEditorAberto = 0;
  cloneEditorSlot = -1;
  cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
  cloneEditorNome[0] = 0;
  cloneEditorLayout = clone01EditorLayoutBase();
  cloneOpcoesAberto = 0;
  cloneOpcoesSlot = -1;
  cloneOpcoesIndice = 0;
  cloneOpcoesFoco = 0;
  cloneOpcoesAbertura = 0.0f;
  memset(cloneOpcoesFocoAnim, 0, sizeof cloneOpcoesFocoAnim);
  psOkDesde = 0; psOkSlot = -1; psOkTentou = 0; psLeitura = 0;
  psOpcoesSuprimir = 0;
  cloneApagarAberto = 0; cloneApagarGravando = 0;
  cloneApagarAbertura = 0.0f; cloneApagarFocoAnim = 0.0f;
  cloneAvisoAberto = 0; cloneAvisoAbertura = 0.0f;
  cloneCopiaAberto = 0; cloneCopiaGravando = 0; cloneCopiaAbertura = 0.0f;
  cloneCopiaFoco = 0; cloneEditorCopiaFonte = 0; cloneEditorCopiaCred = 0;
  memset(cloneCopiaFocoAnim, 0, sizeof cloneCopiaFocoAnim);
  atomic_fetch_add(&apagarGeracao, 1); atomic_store(&resultadoApagar, 0);
  atomic_fetch_add(&copiaGeracao, 1); atomic_store(&resultadoCopia, 0);
  pinSetEtapa = 0; pinRascunho[0] = 0; pinGravando = 0; pinAvisoOk[0] = 0;
  pinMudar = 0; pinRemover = 0; pinApagar = 0; pinAtualTela[0] = 0;
  pinAtrasadoSlot = -1; atomic_store(&resultadoPinAtrasado, 0);
  cloneEditorCriar = 0;
  criarGravando = 0;
  cloneEditorErro[0] = 0;
  pthread_mutex_lock(&criarTrava);
  atomic_fetch_add(&criarGeracao, 1);
  atomic_store(&resultadoCriar, 0);
  pthread_mutex_unlock(&criarTrava);
#endif
  animEntrada = 0.0f;
  animPin = 0.0f;
  cachearte_limpar_referencias_grupo(NV_CACHE_ARTE_GRUPO_PERFIL);
  muralN = 0;
  muralConfigurar();
  muralRevisao = ~0u;
  muralTempo = 0.0f;
  muralBurstTempo = 0.0f;
  muralPressao = 0.0f;
  muralParticulasIniciar();
  muralBurstIniciar();
  atomic_fetch_add(&pinGeracao, 1);
  atomic_store(&resultadoPin, 0);
  // O cursor nasce no perfil ativo. A regra vive em perfis.c porque e ela que
  // um teste sem SDL consegue provar.
  foco = perfis_indice_sugerido();
  contN = -1;
  ambAtual = ambAnt = -1; ambT = 1.0f; ambAtualPronto = 0;
  // A parede do perfil que estava ativo vai para o disco agora, com o catalogo
  // dele em memoria (psparede.h).
  psparede_registrar();
  psestilos_iniciar();
  for (i = 0; i < CONTA_PERFIL_MAX; i++) animFoco[i] = (i == foco) ? 1.0f : 0.0f;
  muralAtualizarAlvosLuz();
  memcpy(muralLuz, muralLuzAlvo, sizeof muralLuz);
  memcpy(muralLuzInicio, muralLuzAlvo, sizeof muralLuzInicio);
  memcpy(muralLuzAlvoAnterior, muralLuzAlvo, sizeof muralLuzAlvoAnterior);
  muralLuzTempo = 0.30f;
}

static void *fioVerificar(void *u) {
  PinTarefa *t = u;
  // A verificacao mora em perfis.c, que e o unico lugar que monta o corpo da
  // RPC. Aqui havia uma segunda copia com snprintf, e ela nao escapava o PIN:
  // uma aspa digitada quebrava o JSON e o servidor recusava tudo.
  // Tres respostas: 1 aceitou, 0 recusou, -1 nao deu para perguntar. O ultimo
  // caso vira -2 aqui (o codigo de "sem conexao" desta tela), e nao -1: dizer
  // "PIN incorreto" a quem esta sem rede e acusar a pessoa do erro do aparelho.
  int v = perfis_verificar_pin(t->indice, t->valor);
  // O PIN sai da memoria assim que deixa de ser necessario. Nao ha log dele em
  // lugar nenhum deste arquivo, e nao pode passar a haver.
  memset(t->valor, 0, sizeof t->valor);
  if (t->geracao == atomic_load(&pinGeracao) && pinDe == t->slot && verificando)
    atomic_store(&resultadoPin, v > 0 ? 1 : (v < 0 ? -2 : -1));
  free(t);
  return NULL;
}

#ifdef NV_TPK_NUVIO_HOME
// The save side of the same contract, for the Set PIN RPC (Methods-06
// submitCompletedPin's "set" branch calls ProfileSyncService.setProfilePin
// with no current PIN).  perfis.c updates the profile's lock only when the
// server accepts — the lock state changes on success alone.
static void *fioDefinir(void *u) {
  PinTarefa *t = u;
  // perfis_definir_pin answers a boolean: 1 accepted, 0 any failure
  // (perfis.c:598-611) — unlike perfis_verificar_pin there is no negative
  // network sentinel at this boundary, so every 0 is the saveFailed state.
  // The Change PIN flow hands the verified current PIN to the same RPC
  // (Methods-06:27 setProfilePin(id, pin, state.currentPin)); a plain set
  // passes NULL.
  int v = perfis_definir_pin(t->indice, t->valor, t->pinAtual[0] ? t->pinAtual : NULL);
  memset(t->valor, 0, sizeof t->valor);
  memset(t->pinAtual, 0, sizeof t->pinAtual);
  if (t->geracao == atomic_load(&pinGeracao) && pinDe == t->slot && pinGravando) {
    atomic_store(&resultadoPin, v > 0 ? 1 : -1);
  } else if (v > 0 && pinDe < 0 && t->geracao == pinAtrasadoGeracao
             && t->slot == pinAtrasadoSlot) {
    // Back closed the overlay while this RPC ran and it still succeeded:
    // official continues after the await (Methods-06:34-41) — keep the
    // completion for the toast, without reopening anything.
    atomic_store(&resultadoPinAtrasado, 1);
  }
  // Every other reply is stale — a fresh overlay or session owns the screen
  // now — and a late FAILURE reopens nothing; both are dropped here.
  free(t);
  return NULL;
}

// The remove side of the same boolean contract (Methods-06:51-68): the
// typed current PIN is the whole request — perfis_remover_pin verifies and
// clears in one RPC and flips the lock only on acceptance
// (perfis.c:606-611) — so every 0 is the incorrectCurrent state.
static void *fioRemover(void *u) {
  PinTarefa *t = u;
  int v = perfis_remover_pin(t->indice, t->valor);
  memset(t->valor, 0, sizeof t->valor);
  memset(t->pinAtual, 0, sizeof t->pinAtual);
  if (t->geracao == atomic_load(&pinGeracao) && pinDe == t->slot && pinGravando) {
    atomic_store(&resultadoPin, v > 0 ? 1 : -1);
  } else if (v > 0 && pinDe < 0 && t->geracao == pinAtrasadoGeracao
             && t->slot == pinAtrasadoSlot) {
    // The cancelled remove still succeeded: the removed toast is kept the
    // same way the saved one is (value 2 = removed, 1 = saved).
    atomic_store(&resultadoPinAtrasado, 2);
  }
  free(t);
  return NULL;
}
#endif

static void escolher(int i) {
  const ContaPerfil *p = perfis_item(i);
  switch (perfis_acao(i)) {
    case PERFIL_ACAO_PIN:
      pinDe = i; pin[0] = 0; pinFoco = PS_PIN_INICIO; pinErrado = pinRede = 0;
      return;
    case PERFIL_ACAO_ENTRAR:
      if (p) perfis_definir_ativo(p->indice);
      concluido = 1;
      return;
    default:
      return;
  }
}

// Starts the async check of the typed PIN (one server round trip, in a thread
// so the screen does not freeze).
static void pinVerificar(void) {
  PinTarefa *t;
  const ContaPerfil *p = perfis_item(pinDe);
#ifdef NV_TPK_NUVIO_HOME
  if (pinSetEtapa) return;   // Set PIN drives create/confirm/save instead
#endif
  if (!pin[0]) return;
  t = malloc(sizeof *t);
  if (!t || !p) { free(t); pinRede = 1; return; }
  t->geracao = atomic_load(&pinGeracao); t->slot = pinDe; t->indice = p->indice;
  snprintf(t->valor, sizeof t->valor, "%s", pin);
  verificando = 1;
  pinErrado = pinRede = 0;
  atomic_store(&resultadoPin, 0);
  if (pthread_create(&fioPin, NULL, fioVerificar, t) == 0) pthread_detach(fioPin);
  else { memset(t->valor, 0, sizeof t->valor); free(t); verificando = 0; pinRede = 1; }
}

#ifdef NV_TPK_NUVIO_HOME
// The state a save leaves when it never gets an answer to consume: the
// typed value is cleared (official pinValue = "" on save failure,
// Methods-06:39-45) while the confirm stage, the draft and the verified
// current PIN stay for the retry, and the screen reports its network state.
static void pinFalhaLancamento(void) {
  memset(pin, 0, sizeof pin);
  pinGravando = 0;
  pinRede = 1;
}

// The save launcher, the twin of pinVerificar for the "set" flow.
static void pinGravar(void) {
  PinTarefa *t;
  const ContaPerfil *p = perfis_item(pinDe);
  if (!pin[0]) return;
  t = malloc(sizeof *t);
  if (!t || !p) { free(t); pinRede = 1; return; }
  t->geracao = atomic_load(&pinGeracao); t->slot = pinDe; t->indice = p->indice;
  snprintf(t->valor, sizeof t->valor, "%s", pin);
  snprintf(t->pinAtual, sizeof t->pinAtual, "%s", pinAtualTela);
  pinGravando = 1;
  pinErrado = pinRede = 0;
  atomic_store(&resultadoPin, 0);
  if (pthread_create(&fioPin, NULL, fioDefinir, t) == 0) pthread_detach(fioPin);
  else {
    // Every PIN the task carries dies here: the new one AND the verified
    // current one the Change flow handed over. pthread_create cannot be
    // forced from the harness, so the task wipe stays unexercised; the
    // screen state is asserted through pinFalhaLancamento.
    memset(t->valor, 0, sizeof t->valor);
    memset(t->pinAtual, 0, sizeof t->pinAtual);
    free(t);
    pinFalhaLancamento();
  }
}

// The remove launcher, the twin of pinGravar for the "verify-remove" flow:
// the typed current PIN is the request itself (Methods-06:51-68), so there
// is nothing to carry and the same in-flight state and Back machinery run.
static void pinTirar(void) {
  PinTarefa *t;
  const ContaPerfil *p = perfis_item(pinDe);
  if (!pin[0]) return;
  t = malloc(sizeof *t);
  if (!t || !p) { free(t); pinRede = 1; return; }
  t->geracao = atomic_load(&pinGeracao); t->slot = pinDe; t->indice = p->indice;
  snprintf(t->valor, sizeof t->valor, "%s", pin);
  pinGravando = 1;
  pinErrado = pinRede = 0;
  atomic_store(&resultadoPin, 0);
  if (pthread_create(&fioPin, NULL, fioRemover, t) == 0) pthread_detach(fioPin);
  else {
    memset(t->valor, 0, sizeof t->valor);
    memset(t->pinAtual, 0, sizeof t->pinAtual);
    free(t);
    pinFalhaLancamento();
  }
}

// handleCompletedPinEntry for type "set" (Methods-06:122-143): the first
// full entry is stashed and the overlay moves to confirm; a matching
// confirmation submits the save; a mismatch restarts create with the
// official copy and shake.
static void pinEtapaCompleta(void) {
  if (pinSetEtapa == 1) {
    snprintf(pinRascunho, sizeof pinRascunho, "%s", pin);
    memset(pin, 0, sizeof pin);
    pinErrado = pinRede = 0;
    pinSetEtapa = 2;
    return;
  }
  if (strcmp(pinRascunho, pin) == 0) { pinGravar(); return; }
  memset(pin, 0, sizeof pin);
  pinRascunho[0] = 0;
  pinSetEtapa = 1;
  pinErrado = 1;
  pinTremor = ajustes_animacoes_reduzidas() ? 0.0f : PS_PIN_TREMOR_NUVIO;
}

// The verify-change stage accepted the current PIN (Methods-06:107-115
// openPinOverlay("set", profile, pin)): the overlay reopens as the two-entry
// set flow, carrying the verified current PIN for the save RPC. Nothing is
// unlocked here — the same overlay just changes mode.
static void pinMudarSeguir(void) {
  snprintf(pinAtualTela, sizeof pinAtualTela, "%s", pin);
  memset(pin, 0, sizeof pin);
  pinRascunho[0] = 0;
  pinFoco = PS_PIN_INICIO;
  pinErrado = pinRede = 0;
  pinMudar = 0;
  pinSetEtapa = 1;
}
#endif

// One digit, from the pad or the remote's number keys. The 4th one verifies.
static void pinDigito(int digito) {
  size_t z = strlen(pin);
  if (z >= PS_PIN_LEN) return;
  pin[z] = (char)('0' + digito); pin[z + 1] = 0;
  pinErrado = pinRede = 0;
#ifdef NV_TPK_NUVIO_HOME
  // Remove mode: the 4th digit launches the clear RPC (the typed PIN is
  // the request) instead of the verify RPC.
  if (z + 1 == PS_PIN_LEN && pinRemover) pinTirar();
  else
#endif
  if (z + 1 == PS_PIN_LEN) pinVerificar();
#ifdef NV_TPK_NUVIO_HOME
  // Set mode: the 4th digit drives create/confirm instead of the verify RPC.
  if (pinSetEtapa && z + 1 == PS_PIN_LEN) pinEtapaCompleta();
#endif
}

#ifdef NV_TPK_NUVIO_HOME
// D-pad movement on the keypad grid, shared by the normal flow and the
// save-in-progress flow: the official keydown handler still routes arrows to
// the keypad navigation while the save RPC runs (Methods-06:184-189), with
// only entry/delete/activate blocked. Returns 1 when k was an arrow.
static int pinMover(SDL_Keycode k) {
  if (k == SDLK_LEFT) {
    if (pinFoco % PS_TECLA_COLS > 0 && pinFoco - 1 != PS_PIN_VAZIO) pinFoco--;
    return 1;
  }
  // The official bottom row ends with an empty cell; do not focus it.
  if (k == SDLK_RIGHT && pinFoco + 1 == PS_PIN_VAZIO) return 1;
  if (k == SDLK_RIGHT) { if (pinFoco % PS_TECLA_COLS < PS_TECLA_COLS - 1) pinFoco++; return 1; }
  if (k == SDLK_UP)    { if (pinFoco >= PS_TECLA_COLS) pinFoco -= PS_TECLA_COLS; return 1; }
  if (k == SDLK_DOWN)  {
    if (pinFoco + PS_TECLA_COLS < PS_TECLA_COLS * PS_TECLA_LINS) {
      pinFoco += PS_TECLA_COLS;
      if (pinFoco == PS_PIN_VAZIO) pinFoco = PS_PIN_ZERO;   // "7" goes down to "0"
    }
    return 1;
  }
  return 0;
}
#endif

static void eventoPin(SDL_Keycode k) {
#ifdef NV_TPK_NUVIO_HOME
  // Official isPinOperationInProgress: no entry, no delete, no activate
  // while the save RPC runs (Methods-06:170-177,191-196). Two exceptions —
  // the D-pad still moves the keypad focus (:184-189), and Back closes the
  // overlay even in flight (:179-182): closePinOverlay resets the
  // stage/draft and returns focus to the profile card
  // (Methods-05:308-342), and the in-flight worker's answer is stranded by
  // the new generation.
  if (pinGravando) {
    if (k == SDLK_AC_BACK || k == SDLK_ESCAPE) {
      // The RPC keeps running past the close (Methods-06:20-49 continue
      // after the await): record this worker so a late SUCCESS can still
      // raise the toast, while the generation bump keeps every other stale
      // reply stranded.
      pinAtrasadoGeracao = atomic_load(&pinGeracao);
      pinAtrasadoSlot = pinDe;
      atomic_fetch_add(&pinGeracao, 1); atomic_store(&resultadoPin, 0);
      pinGravando = 0; pinRede = 0; pinErrado = 0;
      pinSetEtapa = 0; pinRascunho[0] = 0;
      pinMudar = 0; pinRemover = 0; pinApagar = 0; pinAtualTela[0] = 0;
      memset(pin, 0, sizeof pin);
      pinDe = -1;
      return;
    }
    pinMover(k);
    return;
  }
#endif
  if (verificando) {
#ifdef NV_TPK_NUVIO_HOME
    // Official handlePinOverlayKeyDown (Methods-06:167-189): Back closes the
    // overlay even while the verify runs, and the D-pad still routes — only
    // entry, delete and activate are blocked. closePinOverlay
    // (Methods-05:308-342) resets the change stage and the carried PIN, and
    // the generation bump strands the in-flight reply.
    if (k == SDLK_AC_BACK || k == SDLK_ESCAPE) {
      atomic_fetch_add(&pinGeracao, 1); atomic_store(&resultadoPin, 0);
      verificando = 0; pinRede = 0; pinErrado = 0;
      pinDe = -1;
      pinSetEtapa = 0; pinRascunho[0] = 0;
      pinMudar = 0; pinRemover = 0; pinApagar = 0; pinAtualTela[0] = 0;
      memset(pin, 0, sizeof pin);
      return;
    }
    if (pinMover(k)) return;
#endif
    if (k == SDLK_AC_BACK || k == SDLK_ESCAPE) {
      atomic_fetch_add(&pinGeracao, 1); atomic_store(&resultadoPin, 0);
      verificando = 0; pinRede = 0; pinErrado = 0;
    }
    return;
  }
  if (k == SDLK_AC_BACK || k == SDLK_ESCAPE) {
#ifdef NV_TPK_NUVIO_HOME
    // Official handlePinOverlayKeyDown (Methods-06:179-182): Escape and
    // Tizen Back close the overlay immediately, whatever is typed — digit
    // deletion is Backspace/Delete's job (:170-177). Legacy keeps its
    // digit-first Back.
    pinDe = -1;
    pinSetEtapa = 0; pinRascunho[0] = 0;
    pinMudar = 0; pinRemover = 0; pinApagar = 0; pinAtualTela[0] = 0;
    memset(pin, 0, sizeof pin);
    pinErrado = pinRede = 0;
    return;
#else
    if (pin[0]) { pin[strlen(pin) - 1] = 0; pinErrado = pinRede = 0; }
    else pinDe = -1;
    return;
#endif
  }
  // The remote's number keys type straight in, wherever the focus is.
  if (k >= SDLK_0 && k <= SDLK_9) { pinDigito((int)(k - SDLK_0)); return; }
  if (k >= SDLK_KP_1 && k <= SDLK_KP_9) { pinDigito((int)(k - SDLK_KP_1) + 1); return; }
  if (k == SDLK_KP_0) { pinDigito(0); return; }
#ifdef NV_TPK_NUVIO_HOME
  if (k == SDLK_BACKSPACE || k == SDLK_DELETE) { if (pin[0]) { pin[strlen(pin) - 1] = 0; pinErrado = pinRede = 0; } return; }
#else
  if (k == SDLK_BACKSPACE) { if (pin[0]) { pin[strlen(pin) - 1] = 0; pinErrado = pinRede = 0; } return; }
#endif
#ifdef NV_TPK_NUVIO_HOME
  if (pinMover(k)) return;
#else
  if (k == SDLK_LEFT) {
    if (pinFoco % PS_TECLA_COLS > 0 && pinFoco - 1 != PS_PIN_VAZIO) pinFoco--;
    return;
  }
  if (k == SDLK_RIGHT) { if (pinFoco % PS_TECLA_COLS < PS_TECLA_COLS - 1) pinFoco++; return; }
  if (k == SDLK_UP)    { if (pinFoco >= PS_TECLA_COLS) pinFoco -= PS_TECLA_COLS; return; }
  if (k == SDLK_DOWN)  {
    if (pinFoco + PS_TECLA_COLS < PS_TECLA_COLS * PS_TECLA_LINS) {
      pinFoco += PS_TECLA_COLS;
      if (pinFoco == PS_PIN_VAZIO) pinFoco = PS_PIN_ZERO;   // "7" goes down to "0"
    }
    return;
  }
#endif
  if (k != SDLK_RETURN && k != SDLK_KP_ENTER) return;

  if (pinFoco == PS_PIN_APAGAR) { if (pin[0]) pin[strlen(pin) - 1] = 0; return; }
  if (pinFoco == PS_PIN_VAZIO) return;
  pinDigito(pinFoco == PS_PIN_ZERO ? 0 : pinFoco + 1);
}

static void perfilFocar(int slot, int indice) {
  const ContaPerfil *p = perfis_item(slot);
  if (!preparando && pinDe < 0 && p && p->indice == indice) {
#ifdef NV_TOUCH_UI
    psToqueLivre = 0;
#endif
    foco = slot;
  }
}

#ifdef NV_TPK_NUVIO_HOME
// Official entry route: the profile-card hold opens the "Profile Options"
// dialog (profileSelectionScreenMethods-05:213-239) and only its Edit action
// opens this editor. The selected profile ID stays fixed while editing.
static void cloneEditorAbrir(int slot) {
  const ContaPerfil *p = perfis_item(slot);
  if (!p || preparando || pinDe >= 0) return;
  cloneEditorSlot = slot;
  cloneEditorIndice = p->indice;
  cloneEditorAberto = 1;
  cloneEditorCriar = 0;
  // Official edit mode (profileSelectionScreenMethods-05 openEditEditor):
  // focus starts on the name field, the copy-source button is create-only and
  // the picker starts on the "all" category with nothing selected.
  cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
  cloneEditorLayout = clone01EditorLayoutBase();
  snprintf(cloneEditorNome, sizeof cloneEditorNome, "%s", p->nome);
}

// openCreateEditor (Methods-02): the same shell, empty name, focus on the
// name field.  The preview is a mold with the official default colour
// (getDefaultProfileColor, mapProfileRow) and no avatar — the create RPC
// carries exactly name + default colour (ProfileManager.createProfile's
// submitEditor call, Methods-06:292-298).
static void cloneEditorCriarAbrir(void) {
  if (preparando || pinDe >= 0 || perfis_n() >= PS_HOME_MAX) return;
  memset(&cloneEditorMolde, 0, sizeof cloneEditorMolde);
  snprintf(cloneEditorMolde.corHex, sizeof cloneEditorMolde.corHex, "%s", "#1E88E5");
  cloneEditorSlot = -1;
  cloneEditorAberto = 1;
  cloneEditorCriar = 1;
  cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
  cloneEditorLayout = clone01EditorLayoutBase();
  cloneEditorNome[0] = 0;
  // The copy-source button is create-only and needs a possible source
  // (Methods-02: the button renders when mode is create and profiles exist).
  cloneEditorCopiaFonte = 0;
  cloneEditorCopiaCred = 0;
  cloneEditorLayout.hasCopy = perfis_n() > 0;
  // In both modes a non-blank name enables the submit button.
  cloneEditorLayout.canSubmit = 0;
}

static void cloneEditorFechar(void) {
  if (teclado_aberto()) {
    // The shared keyboard owns its own cancel path; the editor remains the
    // modal behind it until the next Back closes the field.
    return;
  }
  if (criarGravando) return;   // the await owns the overlay (submitEditor)
  cloneEditorAberto = 0;
  cloneEditorSlot = -1;
  cloneEditorCriar = 0;
  cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
}

// The create side of the save contract.  Methods-06 submitEditor's create
// branch calls ProfileManager.createProfile (name + default colour only,
// Methods-06:292-298) and then refocuses the chooser on the new card
// (pendingFocusKey profile:<index>).  The native RPC answers first and the
// list grows only on acceptance — the same server-is-authority rule as the
// PIN saves — so the overlay stays up ("Creating…") until the answer, and a
// refusal keeps the typed name for the retry.  The thread mirrors
// fioDefinir; the round trip must not freeze the frame clock.
typedef struct {
  unsigned geracao; uint64_t sessao; int indice; char nome[64];
  int copiaFonte, copiaCred;
} CriarTarefa;
static void cloneEditorCriarResultado(int v) {
  criarGravando = 0;
  if (v > 0) {
    // Created: the new profile sits at the end of the list (perfis_criar
    // appends) — the official focus key "profile:<index>".
    if (cloneEditorCriar) foco = perfis_n() - 1;
    else {
      for (int i = 0; i < perfis_n(); ++i) {
        const ContaPerfil *p = perfis_item(i);
        if (p && p->indice == cloneEditorIndice) { foco = i; break; }
      }
    }
    if (foco < 0) foco = 0;
    cloneEditorAberto = 0;
    cloneEditorSlot = -1;
    cloneEditorCriar = 0;
    cloneEditorErro[0] = 0;
    cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
  } else {
    snprintf(cloneEditorErro, sizeof cloneEditorErro, "%s",
             cloneEditorCriar ? "Could not create the profile. Try again."
                             : "Could not save the profile. Try again.");
  }
}
static void *fioCriarFn(void *u) {
  CriarTarefa *t = u;
  int v = t->indice ? perfis_renomear(t->nome, t->indice, t->sessao)
                    : perfis_criar(t->nome, t->sessao);
  // Official create branch (Methods-06:305-314): after a successful create,
  // a chosen copy source copies its settings into the new profile; a copy
  // failure only warns and never un-creates the profile.
  if (!t->indice && v > 0 && t->copiaFonte > 0)
    perfis_copiar_ajustes(t->copiaFonte, v, t->copiaCred, t->sessao);
  memset(t->nome, 0, sizeof t->nome);
  pthread_mutex_lock(&criarTrava);
  if (t->geracao == atomic_load(&criarGeracao))
    atomic_store(&resultadoCriar, v > 0 ? 1 : -1);
  pthread_mutex_unlock(&criarTrava);
  free(t);
  return NULL;
}
static void cloneEditorSubmeter(void) {
  CriarTarefa *t = malloc(sizeof *t);
  cloneEditorErro[0] = 0;
  if (!t) { atomic_store(&resultadoCriar, -1); return; }
  t->geracao = atomic_load(&criarGeracao);
  t->sessao = perfis_sessao_geracao();
  t->indice = cloneEditorCriar ? 0 : cloneEditorIndice;
  t->copiaFonte = cloneEditorCriar ? cloneEditorCopiaFonte : 0;
  t->copiaCred = cloneEditorCriar ? cloneEditorCopiaCred : 0;
  snprintf(t->nome, sizeof t->nome, "%s", cloneEditorNome);
  criarGravando = 1;
  atomic_store(&resultadoCriar, 0);
  if (pthread_create(&fioCriar, NULL, fioCriarFn, t) == 0) pthread_detach(fioCriar);
  else {
    memset(t->nome, 0, sizeof t->nome);
    free(t);
    criarGravando = 0;
    atomic_store(&resultadoCriar, -1);
  }
}

static void cloneEditorEvento(const SDL_Event *e) {
  SDL_Keycode k = e ? e->key.keysym.sym : SDLK_UNKNOWN;
  Clone01EditorFocus seguinte;
  int r;
  if (teclado_aberto()) {
    teclado_evento(e);
    return;
  }
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) {
    cloneEditorFechar();
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    if (e->key.repeat || criarGravando) return;   // the create await owns the overlay
    if (cloneEditorFoco.kind == CLONE01_EDITOR_NAME) {
      teclado_abrir_com("Profile name", "Enter a name for this profile.",
                        20, NULL, cloneEditorNome);
      return;
    }
    if (cloneEditorFoco.kind == CLONE01_EDITOR_COPY) {
      cloneCopiaAbrirSetup();
      return;
    }
    if (cloneEditorFoco.kind == CLONE01_EDITOR_SUBMIT) {
      if (cloneEditorLayout.canSubmit) cloneEditorSubmeter();
      return;
    }
    if (cloneEditorFoco.kind == CLONE01_EDITOR_CANCEL) cloneEditorFechar();
    return;
  }
  if (k != SDLK_LEFT && k != SDLK_RIGHT && k != SDLK_UP && k != SDLK_DOWN) return;
  r = clone01EditorMove(cloneEditorLayout, cloneEditorFoco, (int)k, &seguinte);
  if (r) cloneEditorFoco = seguinte;
}

// 10.10 Profile Options hold entry.  Holding a selected, non-add profile card
// for the official 650ms (PROFILE_HOLD_DELAY_MS, profileSelectionScreen.js:84)
// opens the "Profile Options" dialog (Methods-05 openOptionsDialog:213-271);
// releasing the held Enter must not activate the profile (the hold already
// opened the menu — official suppressEnterUntilKeyUp), the dialog's Edit
// action opens the editor (Methods-07:106-120 "open-edit-profile"), and
// back/dismiss restores focus to the same profile (Methods-05:264-271
// closeOptionsDialog, which restores by profile id, not slot).  Shell from
// components-05.css:400-460 NuvioDialog: backdrop rgba(0,0,0,0.84) with 48px
// side padding; panel 37.5vw wide (360dp at the 960dp reference screen),
// #1a1a1a, 2px rgba(255,255,255,0.06) border, radius 32px, 48px padding, 32px
// column gap.  Enter: backdrop fade 150ms + panel scale 0.9 -> 1 over 150ms
// (components-06.css .nuvio-dialog-panel-enter).  Action buttons per
// components-06.css .nuvio-dialog-button: full-width pill, 20px/32px padding,
// min-height 80px, 28px Medium text (TXT_CALLOUT), #242424 unfocused, focused
// white with #121212 text and the official 1.1 focused scale (300ms spring,
// approximated by a 300ms ramp; color rides the same progress).  The dialog
// title is 40px Medium (components-06.css .nuvio-dialog-title); the guarded
// TXT_LOGIN_CARD is the one native style that carries exactly 40/500.
// Set/Change/Remove PIN landed in 10.12-10.14; Copy Settings and Delete
// landed in 10.15 (perfis_apagar / perfis_copiar_ajustes backends).  The
// native chooser draws no add-profile card and has no management mode, so the
// official add/management guards do not apply.  Pointer/touch activation is
// the official click (Methods-03 bindEvents), never a hold.
#define CLONE01_OPCOES_W_VW         37.5f
#define CLONE01_OPCOES_BG           0.84f
#define CLONE01_OPCOES_PAD          48.0f
#define CLONE01_OPCOES_GAP          32.0f
#define CLONE01_OPCOES_RAIO         32.0f
#define CLONE01_OPCOES_BOTAO_MIN    80.0f
#define CLONE01_OPCOES_BOTAO_PAD_V  20.0f
#define CLONE01_OPCOES_BOTAO_PAD_X  32.0f
#define CLONE01_OPCOES_TITULO       TXT_LOGIN_CARD
#define CLONE01_OPCOES_ENTRADA_MS   150.0f
#define CLONE01_OPCOES_FOCO_MS      300.0f
#define CLONE01_OPCOES_ESCALA_FOCO  1.1f

static float clone01OpcoesPainelW(float viewportW) {
  return viewportW * CLONE01_OPCOES_W_VW / 100.0f;
}
static float clone01OpcoesBotaoH(float lineH) {
  return fmaxf(CLONE01_OPCOES_BOTAO_MIN,
               lineH + 2.0f * CLONE01_OPCOES_BOTAO_PAD_V);
}

// restoreFocus resolves the official pendingFocusKey "profile:<id>" against
// the list as it is NOW.  The held slot alone would point at a different
// person if the sync reordered the list while the dialog was open, so the
// profile_index is the key and the slot is only the lookup result.
static int clone01OpcoesSlotDoIndice(const int *indices, int n, int indice) {
  int i;
  if (!indices || indice <= 0) return -1;
  for (i = 0; i < n; i++)
    if (indices[i] == indice) return i;
  return -1;
}
static int clone01OpcoesRestaurarFoco(int indice, int n) {
  int i, idx[CONTA_PERFIL_MAX];
  if (n > CONTA_PERFIL_MAX) n = CONTA_PERFIL_MAX;
  for (i = 0; i < n; i++) {
    const ContaPerfil *p = perfis_item(i);
    idx[i] = p ? p->indice : 0;
  }
  i = clone01OpcoesSlotDoIndice(idx, n, indice);
  if (i >= 0) return i;
  return n > 0 ? 0 : -1;   // official fallback: the first card ("profile:1")
}

static void cloneOpcoesFechar(void) {
  foco = clone01OpcoesRestaurarFoco(cloneOpcoesIndice, perfis_n());
  cloneOpcoesAberto = 0;
  cloneOpcoesSlot = -1;
  cloneOpcoesIndice = 0;
  cloneOpcoesFoco = 0;
  cloneOpcoesAbertura = 0.0f;
  memset(cloneOpcoesFocoAnim, 0, sizeof cloneOpcoesFocoAnim);
  psOpcoesSuprimir = 0;  // the latch dies with the dialog
}

// Remote hold entry (startPendingProfileHold -> openOptionsDialog).
static void cloneOpcoesAbrir(int slot) {
  const ContaPerfil *p = perfis_item(slot);
  if (!p || preparando || pinDe >= 0 || cloneEditorAberto || cloneOpcoesAberto) return;
  cloneOpcoesAberto = 1;
  cloneOpcoesSlot = slot;
  cloneOpcoesIndice = p->indice;
  cloneOpcoesFoco = 0;
  cloneOpcoesAbertura = 0.0f;   // enter animation starts on this open
  memset(cloneOpcoesFocoAnim, 0, sizeof cloneOpcoesFocoAnim);
  // Official NuvioDialog constructs with _enterSuppressed =
  // suppressEnterUntilKeyUp, always true for Profile Options
  // (nuvioDialog.js:78-85, Methods-05:181-182): every open arms the latch,
  // including a release-open whose triggering keyup was already dispatched
  // and never reached this dialog.
  psOpcoesSuprimir = 1;
}


// Methods-07 "open-edit-profile": the dialog closes and the editor opens for
// the same profile.
static void cloneOpcoesEditar(void) {
  int slot = cloneOpcoesSlot;
  cloneOpcoesFechar();
  cloneEditorAbrir(slot);
}

// The PIN row exists for every profile: an unlocked one (PERFIL_ACAO_ENTRAR)
// offers the set flow (10.12), a locked one (PERFIL_ACAO_PIN) the
// verify-change flow (10.13) — official
// pinEnabled ? PROFILE_PIN_TEXT.change : PROFILE_PIN_TEXT.set
// (Methods-05:124-131).
static int cloneOpcoesTemPin(int slot) {
  return perfis_acao(slot) == PERFIL_ACAO_ENTRAR;
}
static int cloneOpcoesLinhaPin(int slot) {
  int a = perfis_acao(slot);
  return a == PERFIL_ACAO_ENTRAR || a == PERFIL_ACAO_PIN;
}
// 10.15: Copy Settings exists when another profile could be the source
// (official getVisibleProfiles().length > 1 spread, Methods-05:145-157) and
// Delete exists for every non-primary profile (Methods-05:158-172). Row
// order is the official buttons array: Edit, Set/Change PIN, Remove PIN
// (locked only), Copy Settings, Delete.
enum {
  CLONE01_OPCAO_EDIT = 0,
  CLONE01_OPCAO_PIN,
  CLONE01_OPCAO_REMOVER_PIN,
  CLONE01_OPCAO_COPIAR,
  CLONE01_OPCAO_APAGAR
};
static int cloneOpcoesTemCopiar(void) { return perfis_n() > 1; }
static int cloneOpcoesTemApagar(int slot) {
  const ContaPerfil *p = perfis_item(slot);
  return p && p->indice != 1 && !p->primario;
}
// Pure row-index -> action mapping for a given row set (the test drives it
// without profile fixtures); -1 outside the stack.
static int clone01OpcoesAcao(int temPin, int temRemover, int temCopiar,
                             int temApagar, int linha) {
  int acoes[5], n = 0;
  acoes[n++] = CLONE01_OPCAO_EDIT;
  if (temPin) acoes[n++] = CLONE01_OPCAO_PIN;
  if (temRemover) acoes[n++] = CLONE01_OPCAO_REMOVER_PIN;
  if (temCopiar) acoes[n++] = CLONE01_OPCAO_COPIAR;
  if (temApagar) acoes[n++] = CLONE01_OPCAO_APAGAR;
  if (linha < 0 || linha >= n) return -1;
  return acoes[linha];
}
static int cloneOpcoesAcaoDaLinha(int slot, int linha) {
  return clone01OpcoesAcao(cloneOpcoesLinhaPin(slot),
                           perfis_acao(slot) == PERFIL_ACAO_PIN,
                           cloneOpcoesTemCopiar(),
                           cloneOpcoesTemApagar(slot), linha);
}
static int cloneOpcoesLinhas(int slot) {
  return 1 + (cloneOpcoesLinhaPin(slot) ? 1 : 0)
           + (perfis_acao(slot) == PERFIL_ACAO_PIN ? 1 : 0)
           + (cloneOpcoesTemCopiar() ? 1 : 0)
           + (cloneOpcoesTemApagar(slot) ? 1 : 0);
}

// Official NuvioDialog arrow navigation clamps at the stack's ends.
static int clone01OpcoesFocoMover(int foco, int linhas, int delta) {
  int alvo = foco + delta;
  if (alvo < 0) alvo = 0;
  if (alvo > linhas - 1) alvo = linhas - 1;
  return alvo;
}

// Methods-05 PIN button (Methods-05:124-131): the dialog closes and the pin
// overlay opens in the flow the live lock state picks — the two-entry "set"
// flow for an unlocked profile (openPinOverlay type "set", 10.12) or the
// current-PIN "verify-change" stage for a locked one (10.13).
static void cloneOpcoesDefinir(void) {
  int slot = cloneOpcoesSlot;
  // The PIN row's eligibility is decided per draw, but activation can arrive
  // after that render: recheck the live lock state before launching — the
  // set flow must not launch for a profile that turned locked, nor the
  // change flow for one that turned unlocked. A stale no keeps the dialog
  // open, where the row list recomputes on the next draw.
  if (!cloneOpcoesLinhaPin(slot)) return;
  cloneOpcoesFechar();
  if (!perfis_item(slot)) return;
  pinDe = slot;
  pin[0] = 0;
  pinFoco = PS_PIN_INICIO;
  pinErrado = pinRede = 0;
  pinRascunho[0] = 0;
  pinAtualTela[0] = 0;
  if (cloneOpcoesTemPin(slot)) { pinMudar = 0; pinSetEtapa = 1; }
  else { pinMudar = 1; pinSetEtapa = 0; }
}

// Methods-05 protected-profile Remove row (Methods-05:133-143): the dialog
// closes and the pin overlay opens as the single-entry "verify-remove" flow,
// where the typed current PIN is the whole request (10.14).
static void cloneOpcoesRemover(void) {
  int slot = cloneOpcoesSlot;
  // The Remove row's eligibility is decided per draw, but activation can
  // arrive after that render: recheck the live lock state before launching —
  // a profile that turned unlocked in the meantime keeps the dialog open,
  // where the row list recomputes on the next draw.
  if (perfis_acao(slot) != PERFIL_ACAO_PIN) return;
  cloneOpcoesFechar();
  if (!perfis_item(slot)) return;
  pinDe = slot;
  pin[0] = 0;
  pinFoco = PS_PIN_INICIO;
  pinErrado = pinRede = 0;
  pinRascunho[0] = 0;
  pinAtualTela[0] = 0;
  pinMudar = 0;
  pinRemover = 1;
  pinApagar = 0;
  pinSetEtapa = 0;
}

// 10.15 rows (defined with their dialogs below the Options block).
static void cloneOpcoesCopiar(void);
static void cloneOpcoesApagar(void);

static void cloneOpcoesAtivarAcao(int acao) {
  switch (acao) {
    case CLONE01_OPCAO_EDIT: cloneOpcoesEditar(); break;
    case CLONE01_OPCAO_PIN: cloneOpcoesDefinir(); break;
    case CLONE01_OPCAO_REMOVER_PIN: cloneOpcoesRemover(); break;
    case CLONE01_OPCAO_COPIAR: cloneOpcoesCopiar(); break;
    case CLONE01_OPCAO_APAGAR: cloneOpcoesApagar(); break;
    default: break;
  }
}

static void cloneOpcoesFocarAlvo(int a, int b) {
  (void)b;
  if (cloneOpcoesAberto) cloneOpcoesFoco = a;
}

static void cloneOpcoesAtivarAlvo(int a, int b) {
  (void)b;
  if (!cloneOpcoesAberto) return;
  cloneOpcoesAtivarAcao(cloneOpcoesAcaoDaLinha(cloneOpcoesSlot, a));
}

// Official backdrop click (nuvioDialog.js mount: e.target === backdrop) only
// dismisses outside the panel; the panel body absorbs it.  The four strips
// keep that split, so a click on the panel padding never closes the dialog.
static void cloneOpcoesFundoAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneOpcoesAberto) cloneOpcoesFechar();
}

static GfxRect clone01OpcoesEscalaRetangulo(GfxRect r, float cx, float cy, float s) {
  return (GfxRect){ cx + (r.x - cx) * s, cy + (r.y - cy) * s, r.w * s, r.h * s };
}

static void cloneOpcoesEvento(const SDL_Event *e) {
  SDL_Keycode k = e ? e->key.keysym.sym : SDLK_UNKNOWN;
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) {
    cloneOpcoesFechar();
    return;
  }
  if (k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT) {
    // Official NuvioDialog (nuvioDialog.js:296-325): Down and Right share
    // _focusIndex(+1), Up and Left share -1; the stack ends clamp.
    int linhas = cloneOpcoesSlot >= 0 ? cloneOpcoesLinhas(cloneOpcoesSlot) : 1;
    cloneOpcoesFoco = clone01OpcoesFocoMover(cloneOpcoesFoco, linhas,
                                             k == SDLK_DOWN || k == SDLK_RIGHT ? 1 : -1);
    return;
  }
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    // Official NuvioDialog _enterSuppressed (nuvioDialog.js:85,331,349): the
    // Enter press that opened this dialog — a TV firmware repeat delivered
    // as another repeat=0 KEYDOWN included — is blocked until its KEYUP; a
    // fresh press after that keyup activates the focused action.
    if (psOpcoesSuprimir || e->key.repeat) return;
    cloneOpcoesAtivarAcao(cloneOpcoesAcaoDaLinha(cloneOpcoesSlot, cloneOpcoesFoco));
    return;
  }
}

static void cloneOpcoesDesenha(float a) {
  const float vw = NV_TELA_W;
  const float vh = NV_TELA_H;
  const float w = clone01OpcoesPainelW(vw);
  const float px = (vw - w) * 0.5f;
  const float entra = anim_suave(cloneOpcoesAbertura);
  const float s = 0.9f + 0.1f * entra;   // official panel scaleIn(0.9)
  const float da = a * entra;            // official 150ms fadeIn
  TxtLinha titulo, acao;
  GfxRect panel, base, botao;
  float bh, topo, cx, cy;
  int linhas, l;
  if (!perfis_item(cloneOpcoesSlot)) return;
  ponteiro_camada();
  linhas = cloneOpcoesLinhas(cloneOpcoesSlot);
  if (linhas > CLONE01_OPCOES_LINHAS_MAX) linhas = CLONE01_OPCOES_LINHAS_MAX;
  titulo = txt_linha(CLONE01_OPCOES_TITULO, "Profile Options", 255, 255, 255, 255);
  acao = txt_linha(TXT_CALLOUT, "Edit", 255, 255, 255, 255);
  bh = clone01OpcoesBotaoH((float)acao.h);
  topo = CLONE01_OPCOES_PAD + titulo.h
       + (float)linhas * bh + (float)(linhas - 1) * CLONE01_OPCOES_GAP
       + CLONE01_OPCOES_PAD;
  base = (GfxRect){ px, (vh - topo) * 0.5f, w, topo };
  cx = base.x + base.w * 0.5f;
  cy = base.y + base.h * 0.5f;
  panel = clone01OpcoesEscalaRetangulo(base, cx, cy, s);

  gfx_cor((GfxRect){0, 0, vw, vh}, 0.0f, 0.0f, 0.0f, 0.0f, CLONE01_OPCOES_BG * da);
  gfx_cor(panel, CLONE01_OPCOES_RAIO / topo, 0.102f, 0.102f, 0.102f, 1.0f * da);
  gfx_anel_fora(panel, CLONE01_OPCOES_RAIO / topo, 0.0f, 2.0f,
                1.0f, 1.0f, 1.0f, 0.06f * da);
  { GfxRect pt = clone01OpcoesEscalaRetangulo(
        (GfxRect){ base.x + CLONE01_OPCOES_PAD, base.y + CLONE01_OPCOES_PAD, 0, 0 },
        cx, cy, s);
    txt_desenhar_alpha(titulo, pt.x, pt.y, da); }

  // Backdrop strips: outside the panel only.  Buttons are registered after
  // them, so the topmost hit inside the panel is the button.
  ponteiro_alvo(0, 0, vw, panel.y, NULL, cloneOpcoesFundoAlvo, 0, 0);
  ponteiro_alvo(0, panel.y + panel.h, vw, vh - (panel.y + panel.h),
                NULL, cloneOpcoesFundoAlvo, 0, 0);
  ponteiro_alvo(0, panel.y, panel.x, panel.h, NULL, cloneOpcoesFundoAlvo, 0, 0);
  ponteiro_alvo(panel.x + panel.w, panel.y, vw - (panel.x + panel.w), panel.h,
                NULL, cloneOpcoesFundoAlvo, 0, 0);

  // .nuvio-dialog-button: #242424 pill, left-aligned 28px Medium label;
  // focused: white bg, #121212 text and scale(1.1) (components-06.css).
  // Background/color ride the focus progress, the 200ms color tween.
  botao = (GfxRect){ base.x + CLONE01_OPCOES_PAD,
                     base.y + CLONE01_OPCOES_PAD + titulo.h + CLONE01_OPCOES_GAP,
                     w - 2.0f * CLONE01_OPCOES_PAD, bh };
  for (l = 0; l < linhas; l++) {
    int acaoId = cloneOpcoesAcaoDaLinha(cloneOpcoesSlot, l);
    const char *rotulo = acaoId == CLONE01_OPCAO_EDIT ? "Edit"
                       : acaoId == CLONE01_OPCAO_PIN
                         ? (cloneOpcoesTemPin(cloneOpcoesSlot) ? clone01PinBotaoSet()
                                                                : clone01PinBotaoMudar())
                       : acaoId == CLONE01_OPCAO_REMOVER_PIN ? clone01PinBotaoRemover()
                       : acaoId == CLONE01_OPCAO_COPIAR ? clone01OpcoesBotaoCopiar()
                       : clone01OpcoesBotaoApagar();
    float fp = l < CLONE01_OPCOES_LINHAS_MAX ? cloneOpcoesFocoAnim[l] : 0.0f;
    float esc = 1.0f + (CLONE01_OPCOES_ESCALA_FOCO - 1.0f) * fp;
    GfxRect b1, b;
    // The danger row (Delete) carries the official red label at rest; the
    // focused white pill takes it to the same dark text as every other row.
    int fgR = (int)(255.0f + (18.0f - 255.0f) * fp);
    int fgG = acaoId == CLONE01_OPCAO_APAGAR
                ? (int)(92.0f + (18.0f - 92.0f) * fp) : fgR;
    float bg = 0.141f + (1.0f - 0.141f) * fp;
    b1 = (GfxRect){ botao.x - botao.w * (esc - 1.0f) * 0.5f,
                    botao.y - botao.h * (esc - 1.0f) * 0.5f,
                    botao.w * esc, botao.h * esc };
    b = clone01OpcoesEscalaRetangulo(b1, cx, cy, s);
    acao = txt_linha(TXT_CALLOUT, rotulo, fgR, fgG, fgG, 255);
    gfx_cor(b, 0.5f, bg, bg, bg, 1.0f * da);
    txt_desenhar_alpha(acao, b.x + CLONE01_OPCOES_BOTAO_PAD_X * s * esc,
                       b.y + (b.h - acao.h) * 0.5f, da);
    ponteiro_alvo(b.x, b.y, b.w, b.h, cloneOpcoesFocarAlvo,
                  cloneOpcoesAtivarAlvo, l, 0);
    botao.y += bh + CLONE01_OPCOES_GAP;
  }
}

// ---------------------------------------------------------------------------
// 10.15 Delete + Copy Settings dialogs (official NuvioDialog instances:
// openDeleteDialog Methods-06:207-252 widthVw 43.75; the copy-source dialog
// Methods-09 widthVw 45; the copy result Methods-09 widthVw 37.5).  All
// share the Options shell above (backdrop 0.84, panel #1a1a1a radius 32,
// 48px padding, 32px row gap, 150ms enter, subtitle 28/400 #b3b3b3 with
// margin-top -16).  The moldura draws shell/title/subtitle and registers the
// backdrop strips; each dialog then loops its rows like the Options one.
static void clone01DialogoMoldura(float vwPct, const char *titulo,
                                  const char *subtitulo, int linhas,
                                  float abertura, float a,
                                  void (*fundo)(int, int),
                                  float *cxOut, float *cyOut, float *sOut,
                                  float *daOut, GfxRect *linha0, float *bhOut) {
  const float vw = NV_TELA_W, vh = NV_TELA_H;
  const float w = vw * vwPct / 100.0f;
  const float px = (vw - w) * 0.5f;
  const float entra = anim_suave(abertura);
  const float s = 0.9f + 0.1f * entra;
  const float da = a * entra;
  TxtLinha tit = txt_linha(CLONE01_OPCOES_TITULO, titulo, 255, 255, 255, 255);
  TxtLinha med = txt_linha(TXT_CALLOUT, "Edit", 255, 255, 255, 255);
  const float bh = clone01OpcoesBotaoH((float)med.h);
  const float innerW = w - 2.0f * CLONE01_OPCOES_PAD;
  float subH = 0.0f;
  if (subtitulo && subtitulo[0])
    subH = txt_bloco(TXT_DET_SIN, subtitulo, 179, 179, 179, 0, 0, innerW,
                     1.45f, 0.0f, 0);
  const float extra = subH > 0.0f
                        ? subH - 16.0f + CLONE01_OPCOES_GAP
                        : CLONE01_OPCOES_GAP;
  const float topo = CLONE01_OPCOES_PAD + tit.h + extra
                   + (float)linhas * bh
                   + (linhas > 1 ? (float)(linhas - 1) * CLONE01_OPCOES_GAP : 0.0f)
                   + CLONE01_OPCOES_PAD;
  GfxRect base = { px, (vh - topo) * 0.5f, w, topo };
  const float cx = base.x + base.w * 0.5f, cy = base.y + base.h * 0.5f;
  GfxRect panel = clone01OpcoesEscalaRetangulo(base, cx, cy, s);
  ponteiro_camada();
  gfx_cor((GfxRect){0, 0, vw, vh}, 0.0f, 0.0f, 0.0f, 0.0f, CLONE01_OPCOES_BG * da);
  gfx_cor(panel, CLONE01_OPCOES_RAIO / topo, 0.102f, 0.102f, 0.102f, 1.0f * da);
  gfx_anel_fora(panel, CLONE01_OPCOES_RAIO / topo, 0.0f, 2.0f,
                1.0f, 1.0f, 1.0f, 0.06f * da);
  { GfxRect pt = clone01OpcoesEscalaRetangulo(
        (GfxRect){ base.x + CLONE01_OPCOES_PAD, base.y + CLONE01_OPCOES_PAD, 0, 0 },
        cx, cy, s);
    txt_desenhar_alpha(tit, pt.x, pt.y, da);
    if (subH > 0.0f) {
      GfxRect ps = clone01OpcoesEscalaRetangulo(
          (GfxRect){ base.x + CLONE01_OPCOES_PAD,
                     base.y + CLONE01_OPCOES_PAD + tit.h - 16.0f, 0, 0 },
          cx, cy, s);
      txt_bloco(TXT_DET_SIN, subtitulo, 179, 179, 179, ps.x, ps.y, innerW,
                1.45f, da, 0);
    } }
  ponteiro_alvo(0, 0, vw, panel.y, NULL, fundo, 0, 0);
  ponteiro_alvo(0, panel.y + panel.h, vw, vh - (panel.y + panel.h),
                NULL, fundo, 0, 0);
  ponteiro_alvo(0, panel.y, panel.x, panel.h, NULL, fundo, 0, 0);
  ponteiro_alvo(panel.x + panel.w, panel.y, vw - (panel.x + panel.w), panel.h,
                NULL, fundo, 0, 0);
  *cxOut = cx; *cyOut = cy; *sOut = s; *daOut = da;
  *bhOut = bh;
  *linha0 = (GfxRect){ base.x + CLONE01_OPCOES_PAD,
                       base.y + CLONE01_OPCOES_PAD + tit.h + extra,
                       innerW, bh };
}

static const ContaPerfil *clone01PerfilPorIndice(int indice) {
  int i;
  for (i = 0; i < perfis_n(); i++) {
    const ContaPerfil *p = perfis_item(i);
    if (p && p->indice == indice) return p;
  }
  return NULL;
}
static void clone01NomeDoIndice(char *dst, size_t tam, int indice) {
  const ContaPerfil *p = clone01PerfilPorIndice(indice);
  if (p && p->nome[0]) snprintf(dst, tam, "%s", p->nome);
  else snprintf(dst, tam, "Profile %d", indice);
}

// --- Delete confirmation -----------------------------------------------------

static void *fioApagar(void *u) {
  ApagarTarefa *t = u;
  int v = perfis_apagar(t->indice, t->sessao);
  if (t->geracao == atomic_load(&apagarGeracao))
    atomic_store(&resultadoApagar, v ? 1 : -1);
  free(t);
  return NULL;
}

// Official deleteProfile focus (Methods-06:338-346): the remaining profile
// right before the deleted one, else the first remaining card.
static int clone01FocoAposApagar(int apagado) {
  int n = perfis_n(), melhor = -1, melhorIndice = 0, i;
  for (i = 0; i < n; i++) {
    const ContaPerfil *p = perfis_item(i);
    if (p && p->indice < apagado && p->indice > melhorIndice) {
      melhor = i;
      melhorIndice = p->indice;
    }
  }
  if (melhor >= 0) return melhor;
  return n > 0 ? 0 : -1;
}

static void cloneApagarFechar(void) {
  cloneApagarAberto = 0;
  cloneApagarGravando = 0;
  cloneApagarAbertura = 0.0f;
  cloneApagarFocoAnim = 0.0f;
  atomic_fetch_add(&apagarGeracao, 1);
  foco = clone01OpcoesRestaurarFoco(cloneApagarIndice, perfis_n());
}
static void cloneApagarAbrir(int indice) {
  cloneApagarAberto = 1;
  cloneApagarIndice = indice;
  cloneApagarGravando = 0;
  cloneApagarAbertura = 0.0f;
  cloneApagarFocoAnim = 0.0f;
  psOpcoesSuprimir = 1;
}
static void cloneApagarConfirmar(void) {
  ApagarTarefa *t;
  if (!cloneApagarAberto || cloneApagarGravando) return;
  t = malloc(sizeof *t);
  if (!t) return;
  t->geracao = atomic_load(&apagarGeracao);
  t->sessao = perfis_sessao_geracao();
  t->indice = cloneApagarIndice;
  cloneApagarGravando = 1;
  atomic_store(&resultadoApagar, 0);
  if (pthread_create(&fioApagarT, NULL, fioApagar, t) != 0) {
    free(t);
    cloneApagarGravando = 0;
  } else pthread_detach(fioApagarT);
}
// The RPC answer (Methods-06 deleteProfile): success or not, the dialog
// closes over the reloaded list — focus lands on the fallback profile after
// a delete, back on the same card after a refusal.
static void cloneApagarResultadoConsome(void) {
  int r = atomic_load(&resultadoApagar);
  int indice;
  if (!r) return;
  atomic_store(&resultadoApagar, 0);
  if (!cloneApagarAberto) return;
  indice = cloneApagarIndice;
  cloneApagarAberto = 0;
  cloneApagarGravando = 0;
  cloneApagarAbertura = 0.0f;
  cloneApagarFocoAnim = 0.0f;
  foco = r > 0 ? clone01FocoAposApagar(indice)
               : clone01OpcoesRestaurarFoco(indice, perfis_n());
}
// Methods-05 Delete row (:158-172): a locked profile goes through the
// verify-delete PIN stage first (:171); an unlocked one opens the
// confirmation directly (openDeleteDialog, Methods-06:207-252).
static void cloneOpcoesApagar(void) {
  int slot = cloneOpcoesSlot;
  int indice = cloneOpcoesIndice;
  int travado;
  if (!cloneOpcoesTemApagar(slot)) return;
  travado = perfis_acao(slot) == PERFIL_ACAO_PIN;
  cloneOpcoesFechar();
  if (!perfis_item(slot)) return;
  if (travado) {
    pinDe = slot;
    pin[0] = 0;
    pinFoco = PS_PIN_INICIO;
    pinErrado = pinRede = 0;
    pinRascunho[0] = 0;
    pinAtualTela[0] = 0;
    pinMudar = 0;
    pinRemover = 0;
    pinApagar = 1;
    pinSetEtapa = 0;
  } else cloneApagarAbrir(indice);
}
static void cloneApagarFocarAlvo(int a, int b) { (void)a; (void)b; }
static void cloneApagarAtivarAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneApagarAberto) cloneApagarConfirmar();
}
static void cloneApagarFundoAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneApagarAberto && !cloneApagarGravando) cloneApagarFechar();
}
static void cloneApagarEvento(const SDL_Event *e) {
  SDL_Keycode k = e ? e->key.keysym.sym : SDLK_UNKNOWN;
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) {
    if (!cloneApagarGravando) cloneApagarFechar();
    return;
  }
  if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !psOpcoesSuprimir &&
      !e->key.repeat)
    cloneApagarConfirmar();
}
static void cloneApagarDesenha(float a) {
  float cx, cy, s, da, bh;
  GfxRect botao;
  float fp, esc;
  GfxRect b1, b;
  int fgR, fgG;
  TxtLinha acao;
  clone01DialogoMoldura(43.75f, clone01ApagarTitulo(), clone01ApagarSubtitulo(),
                        1, cloneApagarAbertura, a, cloneApagarFundoAlvo,
                        &cx, &cy, &s, &da, &botao, &bh);
  fp = cloneApagarFocoAnim;
  esc = 1.0f + (CLONE01_OPCOES_ESCALA_FOCO - 1.0f) * fp;
  fgR = (int)(255.0f + (18.0f - 255.0f) * fp);
  fgG = (int)(92.0f + (18.0f - 92.0f) * fp);
  b1 = (GfxRect){ botao.x - botao.w * (esc - 1.0f) * 0.5f,
                  botao.y - botao.h * (esc - 1.0f) * 0.5f,
                  botao.w * esc, botao.h * esc };
  b = clone01OpcoesEscalaRetangulo(b1, cx, cy, s);
  acao = txt_linha(TXT_CALLOUT, clone01ApagarBotao(), fgR, fgG, fgG, 255);
  gfx_cor(b, 0.5f, 0.141f + (1.0f - 0.141f) * fp,
          0.141f + (1.0f - 0.141f) * fp, 0.141f + (1.0f - 0.141f) * fp, 1.0f * da);
  txt_desenhar_alpha(acao, b.x + CLONE01_OPCOES_BOTAO_PAD_X * s * esc,
                     b.y + (b.h - acao.h) * 0.5f, da);
  ponteiro_alvo(b.x, b.y, b.w, b.h, cloneApagarFocarAlvo,
                cloneApagarAtivarAlvo, 0, 0);
}

// --- Copy result notice ------------------------------------------------------
static void cloneAvisoFechar(void) {
  cloneAvisoAberto = 0;
  cloneAvisoAbertura = 0.0f;
  foco = clone01OpcoesRestaurarFoco(cloneAvisoAlvo, perfis_n());
}
static void cloneAvisoAbrir(const char *titulo, const char *subtitulo, int alvo) {
  snprintf(cloneAvisoTitulo, sizeof cloneAvisoTitulo, "%s", titulo);
  snprintf(cloneAvisoSubtitulo, sizeof cloneAvisoSubtitulo, "%s", subtitulo);
  cloneAvisoAberto = 1;
  cloneAvisoAlvo = alvo;
  cloneAvisoAbertura = 0.0f;
  psOpcoesSuprimir = 1;
}
static void cloneAvisoFocarAlvo(int a, int b) { (void)a; (void)b; }
static void cloneAvisoAtivarAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneAvisoAberto) cloneAvisoFechar();
}
static void cloneAvisoFundoAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneAvisoAberto) cloneAvisoFechar();
}
static void cloneAvisoEvento(const SDL_Event *e) {
  SDL_Keycode k = e ? e->key.keysym.sym : SDLK_UNKNOWN;
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) {
    cloneAvisoFechar();
    return;
  }
  if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !psOpcoesSuprimir &&
      !e->key.repeat)
    cloneAvisoFechar();
}
static void cloneAvisoDesenha(float a) {
  float cx, cy, s, da, bh;
  GfxRect botao, b;
  TxtLinha acao = txt_linha(TXT_CALLOUT, "Done", 255, 255, 255, 255);
  clone01DialogoMoldura(37.5f, cloneAvisoTitulo, cloneAvisoSubtitulo, 1,
                        cloneAvisoAbertura, a, cloneAvisoFundoAlvo,
                        &cx, &cy, &s, &da, &botao, &bh);
  b = clone01OpcoesEscalaRetangulo(botao, cx, cy, s);
  gfx_cor(b, 0.5f, 0.141f, 0.141f, 0.141f, 1.0f * da);
  txt_desenhar_alpha(acao, b.x + CLONE01_OPCOES_BOTAO_PAD_X * s,
                     b.y + (b.h - acao.h) * 0.5f, da);
  ponteiro_alvo(b.x, b.y, b.w, b.h, cloneAvisoFocarAlvo,
                cloneAvisoAtivarAlvo, 0, 0);
}

// --- Copy Settings source picker ---------------------------------------------
enum {
  CLONE01_COPIA_FONTE = 0,
  CLONE01_COPIA_CRED,
  CLONE01_COPIA_APLICAR,
  CLONE01_COPIA_CANCELAR,
  CLONE01_COPIA_NOVO
};
// Pure row builder (Methods-09 renderCopySettingsDialog): Start Fresh only
// in setup mode, credentials only with a source, Apply with a source (or
// always in setup mode), Cancel always last.
static int clone01CopiaMontaLinhas(int nFontes, int setup, int temFonte,
                                   int *tipos) {
  int n = 0, i;
  if (setup) tipos[n++] = CLONE01_COPIA_NOVO;
  for (i = 0; i < nFontes; i++) tipos[n++] = CLONE01_COPIA_FONTE;
  if (temFonte) tipos[n++] = CLONE01_COPIA_CRED;
  if (temFonte || setup) tipos[n++] = CLONE01_COPIA_APLICAR;
  tipos[n++] = CLONE01_COPIA_CANCELAR;
  return n;
}

static void *fioCopiar(void *u) {
  CopiaTarefa *t = u;
  int v = perfis_copiar_ajustes(t->origem, t->destino, t->cred, t->sessao);
  if (t->geracao == atomic_load(&copiaGeracao))
    atomic_store(&resultadoCopia, v ? 1 : -1);
  free(t);
  return NULL;
}
static int cloneCopiaFontes(int excluirIndice, int *slots, int max) {
  int n = 0, i;
  for (i = 0; i < perfis_n() && n < max; i++) {
    const ContaPerfil *p = perfis_item(i);
    if (p && p->indice != excluirIndice) slots[n++] = i;
  }
  return n;
}
static int cloneCopiaLinhasAtual(int *tipos) {
  int slots[8];
  int nf = cloneCopiaFontes(cloneCopiaSetup ? 0 : cloneCopiaAlvo, slots, 8);
  return clone01CopiaMontaLinhas(nf, cloneCopiaSetup, cloneCopiaFonte > 0, tipos);
}
static void cloneCopiaFechar(void) {
  cloneCopiaAberto = 0;
  cloneCopiaGravando = 0;
  cloneCopiaAbertura = 0.0f;
  memset(cloneCopiaFocoAnim, 0, sizeof cloneCopiaFocoAnim);
  atomic_fetch_add(&copiaGeracao, 1);
  if (cloneCopiaSetup)
    cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_COPY, 0);
  else
    foco = clone01OpcoesRestaurarFoco(cloneCopiaAlvo, perfis_n());
}
static void cloneCopiaAbrir(int setup, int alvo) {
  cloneCopiaSetup = setup;
  cloneCopiaAlvo = alvo;
  cloneCopiaAberto = 1;
  cloneCopiaGravando = 0;
  cloneCopiaAbertura = 0.0f;
  cloneCopiaFoco = 0;
  memset(cloneCopiaFocoAnim, 0, sizeof cloneCopiaFocoAnim);
  psOpcoesSuprimir = 1;
  if (setup) {
    cloneCopiaFonte = cloneEditorCopiaFonte;
    cloneCopiaCred = cloneEditorCopiaCred;
  } else {
    int slots[8], nf = cloneCopiaFontes(alvo, slots, 8), i;
    cloneCopiaCred = 0;
    cloneCopiaFonte = 0;
    // Preferred source: the primary profile, else the first other one
    // (Methods-09 openProfileCopySourceDialog).
    for (i = 0; i < nf; i++) {
      const ContaPerfil *p = perfis_item(slots[i]);
      if (p && p->indice == 1) cloneCopiaFonte = 1;
    }
    if (!cloneCopiaFonte && nf > 0) {
      const ContaPerfil *p = perfis_item(slots[0]);
      cloneCopiaFonte = p ? p->indice : 0;
    }
  }
  if (!cloneCopiaFonte) cloneCopiaCred = 0;
}
static void cloneCopiaAbrirSetup(void) {
  if (cloneCopiaAberto || !cloneEditorAberto || !cloneEditorCriar) return;
  cloneCopiaAbrir(1, 0);
}
// Methods-05 Copy Settings row (:145-157): the dialog closes and the
// source picker opens with this profile as the target.
static void cloneOpcoesCopiar(void) {
  int indice = cloneOpcoesIndice;
  if (!cloneOpcoesTemCopiar()) return;
  cloneOpcoesFechar();
  cloneCopiaAbrir(0, indice);
}
static void cloneCopiaAplicar(void) {
  CopiaTarefa *t;
  if (cloneCopiaSetup) {
    // Back to the editor draft (Methods-09 Apply in setup mode): nothing is
    // copied yet — the create submit applies it after the RPC accepts.
    cloneEditorCopiaFonte = cloneCopiaFonte;
    cloneEditorCopiaCred = cloneCopiaFonte ? cloneCopiaCred : 0;
    cloneCopiaFechar();
    return;
  }
  if (!cloneCopiaFonte || cloneCopiaGravando) return;
  t = malloc(sizeof *t);
  if (!t) return;
  t->geracao = atomic_load(&copiaGeracao);
  t->sessao = perfis_sessao_geracao();
  t->origem = cloneCopiaFonte;
  t->destino = cloneCopiaAlvo;
  t->cred = cloneCopiaCred;
  cloneCopiaGravando = 1;
  atomic_store(&resultadoCopia, 0);
  if (pthread_create(&fioCopiaT, NULL, fioCopiar, t) != 0) {
    free(t);
    cloneCopiaGravando = 0;
  } else pthread_detach(fioCopiaT);
}
static void cloneCopiaAtivarLinha(int linha) {
  int slots[8], tipos[CLONE01_COPIA_MAX];
  int nf = cloneCopiaFontes(cloneCopiaSetup ? 0 : cloneCopiaAlvo, slots, 8);
  int n = clone01CopiaMontaLinhas(nf, cloneCopiaSetup, cloneCopiaFonte > 0, tipos);
  int fi = 0, i;
  if (cloneCopiaGravando || linha < 0 || linha >= n) return;
  for (i = 0; i < linha; i++)
    if (tipos[i] == CLONE01_COPIA_FONTE) fi++;
  switch (tipos[linha]) {
    case CLONE01_COPIA_NOVO:
      cloneCopiaFonte = 0;
      cloneCopiaCred = 0;
      break;
    case CLONE01_COPIA_FONTE: {
      const ContaPerfil *p = perfis_item(slots[fi]);
      if (p) cloneCopiaFonte = p->indice;
      break;
    }
    case CLONE01_COPIA_CRED:
      cloneCopiaCred = !cloneCopiaCred;
      break;
    case CLONE01_COPIA_APLICAR:
      cloneCopiaAplicar();
      break;
    default:
      cloneCopiaFechar();
      break;
  }
}
// The copy answer (Methods-09 applyProfileCopy): the picker closes and the
// official success/error notice takes its place.
static void cloneCopiaResultadoConsome(void) {
  int r = atomic_load(&resultadoCopia);
  char nomeFonte[80], nomeAlvo[80], sub[192];
  int fonte, alvo;
  if (!r) return;
  atomic_store(&resultadoCopia, 0);
  if (!cloneCopiaAberto || cloneCopiaSetup) return;
  fonte = cloneCopiaFonte;
  alvo = cloneCopiaAlvo;
  cloneCopiaAberto = 0;
  cloneCopiaGravando = 0;
  cloneCopiaAbertura = 0.0f;
  memset(cloneCopiaFocoAnim, 0, sizeof cloneCopiaFocoAnim);
  atomic_fetch_add(&copiaGeracao, 1);
  if (r > 0) {
    clone01NomeDoIndice(nomeFonte, sizeof nomeFonte, fonte);
    clone01NomeDoIndice(nomeAlvo, sizeof nomeAlvo, alvo);
    snprintf(sub, sizeof sub, "Settings copied from %s to %s.",
             nomeFonte, nomeAlvo);
    cloneAvisoAbrir("Settings copied", sub, alvo);
  } else {
    cloneAvisoAbrir("Could not copy settings",
                    "Could not copy settings. Try again.", alvo);
  }
}
static void cloneCopiaFocarAlvo(int a, int b) {
  (void)b;
  if (cloneCopiaAberto && !cloneCopiaGravando) cloneCopiaFoco = a;
}
static void cloneCopiaAtivarAlvo(int a, int b) {
  (void)b;
  if (cloneCopiaAberto) cloneCopiaAtivarLinha(a);
}
static void cloneCopiaFundoAlvo(int a, int b) {
  (void)a; (void)b;
  if (cloneCopiaAberto && !cloneCopiaGravando) cloneCopiaFechar();
}
static void cloneCopiaEvento(const SDL_Event *e) {
  SDL_Keycode k = e ? e->key.keysym.sym : SDLK_UNKNOWN;
  int tipos[CLONE01_COPIA_MAX];
  if (cloneCopiaGravando) return;
  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) {
    cloneCopiaFechar();
    return;
  }
  if (k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT) {
    int linhas = cloneCopiaLinhasAtual(tipos);
    cloneCopiaFoco = clone01OpcoesFocoMover(
        cloneCopiaFoco, linhas, k == SDLK_DOWN || k == SDLK_RIGHT ? 1 : -1);
    return;
  }
  if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !psOpcoesSuprimir &&
      !e->key.repeat)
    cloneCopiaAtivarLinha(cloneCopiaFoco);
}
static void cloneCopiaDesenha(float a) {
  float cx, cy, s, da, bh;
  GfxRect botao;
  int slots[8], tipos[CLONE01_COPIA_MAX];
  int nf = cloneCopiaFontes(cloneCopiaSetup ? 0 : cloneCopiaAlvo, slots, 8);
  int linhas = clone01CopiaMontaLinhas(nf, cloneCopiaSetup,
                                       cloneCopiaFonte > 0, tipos);
  char titulo[160], rot[192];
  int l, fi = 0;
  GfxRect b1, b;
  if (cloneCopiaSetup) {
    snprintf(titulo, sizeof titulo, "Profile Settings");
  } else {
    char nomeAlvo[80];
    clone01NomeDoIndice(nomeAlvo, sizeof nomeAlvo, cloneCopiaAlvo);
    snprintf(titulo, sizeof titulo, "Copy Settings to %s", nomeAlvo);
  }
  clone01DialogoMoldura(
      45.0f, titulo,
      cloneCopiaSetup
          ? "Start fresh or copy TV settings from another profile once."
          : "Choose a source profile. Its supported TV settings will replace this profile's settings once.",
      linhas, cloneCopiaAbertura, a, cloneCopiaFundoAlvo,
      &cx, &cy, &s, &da, &botao, &bh);
  for (l = 0; l < linhas; l++) {
    float fp = l < CLONE01_COPIA_MAX ? cloneCopiaFocoAnim[l] : 0.0f;
    float esc = 1.0f + (CLONE01_OPCOES_ESCALA_FOCO - 1.0f) * fp;
    int fg = (int)(255.0f + (18.0f - 255.0f) * fp);
    float bg = 0.141f + (1.0f - 0.141f) * fp;
    TxtLinha acao;
    switch (tipos[l]) {
      case CLONE01_COPIA_NOVO:
        snprintf(rot, sizeof rot, "%sStart Fresh", cloneCopiaFonte ? "" : "✓ ");
        break;
      case CLONE01_COPIA_FONTE: {
        const ContaPerfil *p = perfis_item(slots[fi++]);
        const char *nome = p ? p->nome : "Profile";
        if (p && p->indice == cloneCopiaFonte)
          snprintf(rot, sizeof rot, "✓ %s", nome);
        else
          snprintf(rot, sizeof rot, "%s", nome);
        break;
      }
      case CLONE01_COPIA_CRED:
        snprintf(rot, sizeof rot, "%s",
                 cloneCopiaCred ? "API Keys: Copy Missing Keys"
                                : "API Keys: Do Not Copy");
        break;
      case CLONE01_COPIA_APLICAR:
        snprintf(rot, sizeof rot, "Apply");
        break;
      default:
        snprintf(rot, sizeof rot, "Cancel");
        break;
    }
    b1 = (GfxRect){ botao.x - botao.w * (esc - 1.0f) * 0.5f,
                    botao.y - botao.h * (esc - 1.0f) * 0.5f,
                    botao.w * esc, botao.h * esc };
    b = clone01OpcoesEscalaRetangulo(b1, cx, cy, s);
    acao = txt_linha(TXT_CALLOUT, rot, fg, fg, fg, 255);
    gfx_cor(b, 0.5f, bg, bg, bg, 1.0f * da);
    txt_desenhar_alpha(acao, b.x + CLONE01_OPCOES_BOTAO_PAD_X * s * esc,
                       b.y + (b.h - acao.h) * 0.5f, da);
    ponteiro_alvo(b.x, b.y, b.w, b.h, cloneCopiaFocarAlvo,
                  cloneCopiaAtivarAlvo, l, 0);
    botao.y += bh + CLONE01_OPCOES_GAP;
  }
}

// Enter/focus ramps for the three 10.15 dialogs, same contract as Options.
static void cloneDialogosAnimar(float dt, int reduzida) {
  float adt = dt > 0.0f ? (dt > 0.05f ? 0.05f : dt) : 0.0f;
  int k;
  cloneApagarAbertura = reduzida ? (cloneApagarAberto ? 1.0f : 0.0f)
      : anim_rampa(cloneApagarAbertura, cloneApagarAberto ? 1.0f : 0.0f,
                   adt, CLONE01_OPCOES_ENTRADA_MS);
  cloneApagarFocoAnim = reduzida ? (cloneApagarAberto ? 1.0f : 0.0f)
      : anim_rampa(cloneApagarFocoAnim, cloneApagarAberto ? 1.0f : 0.0f,
                   adt, CLONE01_OPCOES_FOCO_MS);
  cloneAvisoAbertura = reduzida ? (cloneAvisoAberto ? 1.0f : 0.0f)
      : anim_rampa(cloneAvisoAbertura, cloneAvisoAberto ? 1.0f : 0.0f,
                   adt, CLONE01_OPCOES_ENTRADA_MS);
  cloneCopiaAbertura = reduzida ? (cloneCopiaAberto ? 1.0f : 0.0f)
      : anim_rampa(cloneCopiaAbertura, cloneCopiaAberto ? 1.0f : 0.0f,
                   adt, CLONE01_OPCOES_ENTRADA_MS);
  for (k = 0; k < CLONE01_COPIA_MAX; k++) {
    float alvo = (cloneCopiaAberto && k == cloneCopiaFoco) ? 1.0f : 0.0f;
    cloneCopiaFocoAnim[k] = reduzida
        ? alvo : anim_rampa(cloneCopiaFocoAnim[k], alvo, adt,
                            CLONE01_OPCOES_FOCO_MS);
  }
}

#endif

static void perfilAtivar(int slot, int indice) {
  const ContaPerfil *p = perfis_item(slot);
  if (!preparando && pinDe < 0 && p && p->indice == indice) {
    foco = slot;
    escolher(slot);
  }
}
#ifdef NV_TPK_NUVIO_HOME
// The Add Profile card's pointer activation (Methods-07:137-140
// "profileId === 'add'" -> openCreateEditor); no hold menu.
static void perfilAtivarAdd(int slot, int b) {
  (void)b;
  int m = perfis_n();
  if (!preparando && pinDe < 0 && m > 0 && m < PS_HOME_MAX && slot == m) {
    foco = slot;
    cloneEditorCriarAbrir();
  }
}
#endif
static void pinFocar(int tecla, int b) {
  (void)b;
  if (pinDe >= 0 && !verificando && !preparando &&
      tecla >= 0 && tecla < PS_TECLA_COLS * PS_TECLA_LINS && tecla != PS_PIN_VAZIO)
    pinFoco = tecla;
}
static void perfisRetentar(int a, int b) {
  (void)a; (void)b;
  if (!preparando && !perfis_n() && sync_estado() == SYNC_FALHOU) repetir = 1;
}

#ifdef NV_TPK_NUVIO_HOME
// Methods-05 completePendingProfileHold at KEYUP: the release of the held
// Enter decides.  650ms or more on the card the hold started on
// (hasPendingProfileHold) opens the Profile Options dialog and the release
// is consumed — it can neither choose the profile nor press Edit; a quicker
// release (or a long hold whose card lost focus) is the ordinary choice,
// the official activateFocusedNode(node).  Runs before the legacy
// KEYDOWN-only gate, which stays untouched for the flag-off build.
enum { PS_SOLTAR_NADA = 0, PS_SOLTAR_ESCOLHER, PS_SOLTAR_OPCOES };
static int clone01SoltarDecisao(int bloqueado, int longa, int slot, int foco, int n) {
  if (bloqueado) return PS_SOLTAR_NADA;
  if (foco < 0 || foco >= n) return PS_SOLTAR_NADA;
  if (longa && slot == foco) return PS_SOLTAR_OPCOES;   // consumed
  return PS_SOLTAR_ESCOLHER;
}
static int psSoltarOk(const SDL_Event *e) {
  Uint32 desde, duracao;
  SDL_Keycode k;
  int slot, longa;
  if (e->type != SDL_KEYUP || !psOkDesde) return 0;
  k = e->key.keysym.sym;
  if (k != SDLK_RETURN && k != SDLK_KP_ENTER) return 0;
  desde = psOkDesde;
  slot = psOkSlot;
  duracao = SDL_GetTicks() - desde;
  psOkDesde = 0; psOkSlot = -1;  // uma decisao por pressao
  longa = clone01SoltarVeredito(
      clone01SeguroVenceu(psLeitura ? psLeitura : SDL_GetTicks(), desde),
      duracao);
  switch (clone01SoltarDecisao(
      preparando || pinDe >= 0 || cloneEditorAberto || cloneOpcoesAberto ||
      cloneApagarAberto || cloneCopiaAberto || cloneAvisoAberto,
      longa, slot, foco, perfis_n())) {
    case PS_SOLTAR_ESCOLHER: escolher(foco); return 1;
    case PS_SOLTAR_OPCOES: cloneOpcoesAbrir(foco); return 1;
    default: return 0;
  }
}
#endif

void perfilsel_evento(const SDL_Event *e) {
  SDL_Keycode k;
  int m = perfis_n();
#ifdef NV_TPK_NUVIO_HOME
  // Official NuvioDialog _onKeyUp (nuvioDialog.js:349): the first Enter
  // keyup clears _enterSuppressed.  This consumes the release of the press
  // that opened the dialog; releases of unarmed presses still belong to
  // psSoltarOk below.
  if (e->type == SDL_KEYUP && psOpcoesSuprimir &&
      (e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER)) {
    psOpcoesSuprimir = 0;
    return;
  }
  // 10.11: the held Enter's release decides (psSoltarOk), so the KEYUP
  // route runs before the legacy KEYDOWN-only gate, which stays untouched.
  if (psSoltarOk(e)) return;
#endif
  if (e->type != SDL_KEYDOWN) return;
#ifdef NV_TOUCH_UI
  if (psToqueLivre && psToquePasso > 0.0f && m > 0) {
    foco = (int)((psToqueX + (NV_TELA_W - 2.0f * NV_MARGEM_X) * 0.35f) / psToquePasso);
    if (foco >= m) foco = m - 1;
  }
  psToqueLivre = 0;
#endif
  // A escolha ja foi feita: tecla nenhuma muda o cartao enquanto a home do
  // perfil e preparada. O teto de tempo em app.c garante que isto acaba.
  if (preparando) return;
  k = e->key.keysym.sym;
#ifdef NV_TPK_NUVIO_HOME
  if (cloneAvisoAberto) { cloneAvisoEvento(e); return; }
  if (cloneCopiaAberto) { cloneCopiaEvento(e); return; }
  if (cloneApagarAberto) { cloneApagarEvento(e); return; }
  if (cloneEditorAberto) { cloneEditorEvento(e); return; }
  if (cloneOpcoesAberto) { cloneOpcoesEvento(e); return; }
#endif
  if (pinDe >= 0) { eventoPin(k); return; }

  if (k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE) { sair = 1; return; }
  // Com a lista na tela, o OK escolhe. Sem ela (rede caida), o OK e a unica
  // acao que faz sentido: tentar de novo.
  if (m == 0 && sync_estado() == SYNC_FALHOU &&
      (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { repetir = 1; return; }
#ifdef NV_TPK_NUVIO_HOME
  // 10.11 remote long-Enter (Methods-05 startPendingProfileHold /
  // completePendingProfileHold): the keydown arms via psArmarOk (Methods-07
  // activate-focused-node.js:255 — a pending hold on the same focused card
  // keeps its clock; a newly focused card replaces the pending target) and
  // the release decides in psSoltarOk.  Pointer/touch does NOT come through
  // here: the official cards activate on click (Methods-03 bindEvents), so
  // the pointer layer never synthesizes a hold RETURN.  The legacy escolher()
  // branch below stays only for the flag-off build.
  if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
    if (m > 0 && foco == m && !e->key.repeat) { cloneEditorCriarAbrir(); return; }
    if (foco >= 0 && foco < m) psArmarOk(e->key.repeat, foco, SDL_GetTicks());
    return;
  }
#endif
#ifdef NV_TPK_NUVIO_HOME
  if (k == SDLK_RIGHT) { if (foco < clone01UltimoSlot(m)) foco++; }
#else
  if (k == SDLK_RIGHT) { if (foco < m - 1) foco++; }
#endif
  else if (k == SDLK_LEFT) { if (foco > 0) foco--; }
#ifndef NV_TPK_NUVIO_HOME
  else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) escolher(foco);
#endif
}

void perfilsel_atualizar(float dt, Uint32 agora) {
  int i, reduzida = ajustes_animacoes_reduzidas();
  float dtCru = dt;
  (void)agora;
#ifdef NV_TPK_NUVIO_HOME
  // 10.11: record the post-poll frame clock (the segurar.h leitura) and give
  // the hold timer its once-per-press fire (Methods-05 startPendingProfileHold
  // setTimeout): the held card must still be focused (hasPendingProfileHold)
  // and 650ms must have passed at this read — a queued-but-unread KEYUP
  // cannot fake a short press, and a real hold opens the dialog while the
  // key is still down, consuming the later release (suppressEnterUntilKeyUp).
  psLeitura = agora;
  if (psOkDesde && !psOkTentou && clone01SeguroVenceu(agora, psOkDesde)) {
    // The timer is spent at the first read past 650ms even when the checks
    // below fail (official setTimeout): the pending hold then survives for
    // the release decision.
    psOkTentou = 1;
    if (!preparando && pinDe < 0 && !cloneEditorAberto && !cloneOpcoesAberto &&
        !cloneApagarAberto && !cloneCopiaAberto && !cloneAvisoAberto &&
        foco >= 0 && foco < perfis_n() && psOkSlot == foco) {
      psOkDesde = 0;
      cloneOpcoesAbrir(foco);
    }
  }
#endif
#ifdef NV_TPK_NUVIO_HOME
  // 10.10 dialog enter + focused-button scale.  The official transition is
  // 150ms for the panel/backdrop and a ~300ms spring for the 1.1 button
  // scale; a duration ramp keeps both bounded and honors reduced motion.
  { float adt = dt > 0.0f ? (dt > 0.05f ? 0.05f : dt) : 0.0f;
    int k;
    cloneOpcoesAbertura = reduzida ? (cloneOpcoesAberto ? 1.0f : 0.0f)
        : anim_rampa(cloneOpcoesAbertura, cloneOpcoesAberto ? 1.0f : 0.0f,
                     adt, CLONE01_OPCOES_ENTRADA_MS);
    for (k = 0; k < CLONE01_OPCOES_LINHAS_MAX; k++) {
      float alvo = (cloneOpcoesAberto && k == cloneOpcoesFoco) ? 1.0f : 0.0f;
      cloneOpcoesFocoAnim[k] = reduzida
          ? alvo : anim_rampa(cloneOpcoesFocoAnim[k], alvo, adt, CLONE01_OPCOES_FOCO_MS);
    }
  }
  cloneDialogosAnimar(dt, reduzida);
#endif

  // Medir antes do limite para detectar lentidao real. Um intervalo longo e
  // uma pausa/resume, nao pressao sustentada; ele limpa o acumulador.
  if (dtCru < 0.0f || dtCru >= 0.25f) muralPressao = 0.0f;
  else if (!reduzida && dtCru > (1.0f / 30.0f)) {
    muralPressao += dtCru;
    if (muralPressao >= 1.0f && !muralAutoCompacto) {
      muralAutoCompacto = 1;
      muralPartN = 20;
      muralBurstN = 18;
      muralParticulasIniciar();
      muralBurstIniciar();
    }
  } else {
    muralPressao -= dtCru * 2.0f;
    if (muralPressao < 0.0f) muralPressao = 0.0f;
  }
  // O mesmo dt limitado governa fade, mola, foco, PIN e efeitos. Limitar uma
  // vez na entrada evita que o ramo do teclado receba um salto ao retomar.
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.05f) dt = 0.05f;

  ambAtualizar(dt, reduzida);
  muralRecriar();
  contAtualizar();
#ifdef NV_TPK_NUVIO_HOME
  if (cloneEditorAberto && teclado_aberto()) {
    int tr;
    teclado_atualizar(dt, agora);
    tr = teclado_resultado();
    if (tr == TECLADO_PRONTO) {
      snprintf(cloneEditorNome, sizeof cloneEditorNome, "%s", teclado_texto());
      teclado_esquecer();
      cloneEditorLayout.canSubmit = cloneEditorNome[strspn(cloneEditorNome, " \t\r\n")] != 0;
    } else if (tr == TECLADO_CANCELOU) {
      teclado_esquecer();
    }
  }
#endif
  // O pedido acontece no ciclo de atualização, nunca no draw. Assim a capa
  // compartilha o tex_cache da Home e o quadro só consulta GLuint pronto.
  for (i = 0; i < muralN; i++) {
    // Revalidar em todo update marca o item como quente no LRU e substitui o
    // GLuint se o cache o despejou. `qualquer` mantém uma versão menor durante
    // a promoção; o hit não aloca nem baixa e a promoção ocorre uma vez.
    muralTexturas[i] = tex_obter_larg_qualquer(muralCapas[i].url,
                                               muralPedidoLargura());
    if (muralTexturas[i]) {
      if (reduzida) muralFade[i] = 1.0f;
      else if (muralFade[i] < 1.0f) {
        muralFade[i] += dt / 0.30f;
        if (muralFade[i] > 1.0f) muralFade[i] = 1.0f;
      }
    }
  }
  // O visual anda apenas enquanto a tela de escolha esta viva e nao ha PIN na
  // frente. Ao sair, app.c deixa de chamar este ciclo; ao entrar de novo,
  // perfilsel_iniciar zera o relogio. Reduced motion conserva mural e pontos
  // visiveis, mas estaticos.
  if (reduzida) {
    muralTempo = 0.0f;
    muralBurstTempo = 0.0f;
    muralPressao = 0.0f;
  }
  else if (pinDe < 0) {
    muralTempo += dt;
    muralBurstTempo += dt;
  }

  muralAtualizarAlvosLuz();
  { PSCena cena;
    int modo = modoFundo();
    if (modo == PS_FUNDO_FILMES || modo == PS_FUNDO_LUZ || modo == PS_FUNDO_PROJETOR) {
      montarCena(&cena, reduzida);
      psestilos_atualizar(dt, &cena, modo);
    } else if (modo == PS_FUNDO_ARTE) {
      // The light behind a profile with no art and no avatar (#295).
      montarCena(&cena, reduzida);
      psestilos_atualizar(dt, &cena, PS_FUNDO_LUZ);
    } }
  { int mudou = 0;
    for (i = 0; i < 6; i++)
      if (fabsf(muralLuzAlvo[i] - muralLuzAlvoAnterior[i]) > 0.0001f) { mudou = 1; break; }
    if (mudou) {
      memcpy(muralLuzInicio, muralLuz, sizeof muralLuzInicio);
      memcpy(muralLuzAlvoAnterior, muralLuzAlvo, sizeof muralLuzAlvoAnterior);
      muralLuzTempo = 0.0f;
    }
  }
  if (reduzida) {
    memcpy(muralLuz, muralLuzAlvo, sizeof muralLuz);
    memcpy(muralLuzInicio, muralLuzAlvo, sizeof muralLuzInicio);
    memcpy(muralLuzAlvoAnterior, muralLuzAlvo, sizeof muralLuzAlvoAnterior);
    muralLuzTempo = 0.30f;
  } else {
    float t;
    muralLuzTempo += dt;
    t = anim_clamp(muralLuzTempo / 0.30f, 0.0f, 1.0f);
    for (i = 0; i < 6; i++)
      muralLuz[i] = muralLuzInicio[i] + (muralLuzAlvo[i] - muralLuzInicio[i]) * t;
  }

  animEntrada = anim_reduzida(anim_mola(animEntrada, 1.0f, dt, NV_MOLA_TELA),
                              1.0f, reduzida);
  animPin = anim_reduzida(anim_mola(animPin, pinDe >= 0 ? 1.0f : 0.0f, dt, NV_MOLA_TELA),
                          pinDe >= 0 ? 1.0f : 0.0f, reduzida);
  for (i = 0; i < CONTA_PERFIL_MAX; i++) {
    float alvo = (i == foco && pinDe < 0) ? 1.0f : 0.0f;
    animFoco[i] = anim_mola(animFoco[i], alvo, dt,
                            alvo > animFoco[i] ? NV_MOLA_FOCO : NV_MOLA_DESFOCO);
    if (reduzida) animFoco[i] = alvo;
  }

  if (pinTremor > 0.0f) { pinTremor -= dt; if (pinTremor < 0.0f) pinTremor = 0.0f; }
  { int resultado = atomic_load(&resultadoPin);
  if (verificando && resultado) {
    atomic_store(&resultadoPin, 0);
    verificando = 0;
#ifdef NV_TPK_NUVIO_HOME
    // Delete (Methods-06:97-105): a verified current PIN unlocks nothing —
    // the overlay closes and the delete confirmation opens instead.
    if (resultado == 1 && pinApagar) {
      const ContaPerfil *pp = perfis_item(pinDe);
      int indiceApagar = pp ? pp->indice : 0;
      memset(pin, 0, sizeof pin);
      pinApagar = 0;
      pinDe = -1;
      if (indiceApagar > 0) cloneApagarAbrir(indiceApagar);
    }
    // Change PIN (Methods-06:107-115): a verified current PIN unlocks
    // nothing — the same overlay reopens as the set flow, carrying the
    // verified PIN into the save RPC.
    else if (resultado == 1 && pinMudar) pinMudarSeguir();
    else
#endif
    if (resultado == 1) {
      const ContaPerfil *p = perfis_item(pinDe);
      // Gravar o perfil ativo e do fio de desenho, nunca do fio da rede: e ele
      // que escreve em disco e que o resto do app le todo quadro.
      if (p) perfis_definir_ativo(p->indice);
      memset(pin, 0, sizeof pin);
      pinDe = -1;
      concluido = 1;
    } else if (resultado == -2) {
      pinRede = 1;
      memset(pin, 0, sizeof pin);
    } else {
      pinErrado = 1;
      memset(pin, 0, sizeof pin);
#ifdef NV_TPK_NUVIO_HOME
      pinTremor = reduzida ? 0.0f : PS_PIN_TREMOR_NUVIO;
#else
      pinTremor = reduzida ? 0.0f : 0.40f;
#endif
    }
  }
  }
#ifdef NV_TPK_NUVIO_HOME
  // setPinActionMessage (Methods-05:344-359): the action toast clears at its
  // 2600ms deadline. The signed diff survives the Uint32 wraparound, the
  // same property as the hold clock.
  if (pinAvisoOk[0] && (int)(agora - pinAvisoOkAte) >= 0) pinAvisoOk[0] = 0;
  { int atrasado = atomic_load(&resultadoPinAtrasado);
  if (atrasado) {
    // Late success of the save/remove Back cancelled: official continues
    // after the await (Methods-06:34-41,51-68) — the lock already changed
    // in perfis.c, the action toast (saved or removed) still shows and the
    // overlay stays closed. Replies landing while any overlay is open never
    // reach this slot (fioDefinir/fioRemover drop them), so a fresh
    // overlay/session cannot be clobbered.
    const ContaPerfil *p = perfis_item(pinAtrasadoSlot);
    atomic_store(&resultadoPinAtrasado, 0);
    pinAtrasadoSlot = -1;
    snprintf(pinAvisoOk, sizeof pinAvisoOk, "%s",
             atrasado == 2 ? clone01PinRemovida(p ? p->nome : "")
                           : clone01PinSalvo(p ? p->nome : ""));
    pinAvisoOkAte = agora + CLONE01_PIN_TOAST_MS;
  }
  }
  { int resultado = atomic_load(&resultadoCriar);
    if (resultado) {
      atomic_store(&resultadoCriar, 0);
      cloneEditorCriarResultado(resultado);
    }
  }
  cloneApagarResultadoConsome();
  cloneCopiaResultadoConsome();
  { int resultado = atomic_load(&resultadoPin);
  if (pinGravando && resultado) {
    atomic_store(&resultadoPin, 0);
    pinGravando = 0;    if (resultado == 1) {
      // Official closePinOverlay({focusKey: profile:<id>}): the overlay
      // closes and focus stays on the same card.  The lock state changed in
      // perfis.c only because the RPC accepted — never on a failure. The
      // accepted route also raises the action toast — saved for the set
      // flow (Methods-06:34-41), removed for verify-remove (:51-68),
      // mounted screen-level at mount.js:259.
      const ContaPerfil *p = perfis_item(pinDe);
      snprintf(pinAvisoOk, sizeof pinAvisoOk, "%s",
               pinRemover ? clone01PinRemovida(p ? p->nome : "")
                          : clone01PinSalvo(p ? p->nome : ""));
      pinAvisoOkAte = agora + CLONE01_PIN_TOAST_MS;
      memset(pin, 0, sizeof pin);
      pinRascunho[0] = 0;
      pinSetEtapa = 0;
      pinRemover = 0;
      pinApagar = 0;
      pinAtualTela[0] = 0;
      pinDe = -1;
    } else {
      // Boolean contract: every non-acceptance is the official save failure,
      // which keeps the confirm stage and the draft (Methods-06:39-45) —
      // for verify-remove the change stage stays armed with incorrectCurrent
      // (:64-68, the copy comes from the support-line slot).
      pinErrado = 1;
      memset(pin, 0, sizeof pin);
      pinTremor = reduzida ? 0.0f : PS_PIN_TREMOR_NUVIO;
    }
  }
  }
#endif
#ifdef NV_TPK_NUVIO_HOME
  // The create card remains a focus stop across idle frames.
  { int limite = clone01UltimoSlot(perfis_n());
    if (foco > limite) foco = limite < 0 ? 0 : limite; }
#else
  if (foco >= perfis_n()) foco = perfis_n() > 0 ? perfis_n() - 1 : 0;
#endif

  // NAO concluir enquanto o ciclo que BUSCA os perfis ainda esta rodando E a
  // lista ainda esta vazia.
  //
  // O defeito que isto conserta: app.c troca para esta tela logo depois de
  // chamar sync_iniciar(), que e assincrono. No primeiro quadro perfis_n() e 0
  // porque a resposta nao chegou — e "0 perfis" e indistinguivel de "conta de
  // uma pessoa so". A tela se dispensava sozinha ANTES de existir, e uma conta
  // de duas pessoas caia no perfil 1 em silencio: o app sincronizava e
  // ESCREVIA progresso no perfil errado, sem nunca perguntar.
  //
  // Com o cache em disco a lista costuma existir no primeiro quadro, e ai a
  // tela ja e util enquanto o ciclo confirma — por isso a guarda olha tambem o
  // perfis_n(), e nao so o estado do sync.
  if (sync_estado() == SYNC_RODANDO && perfis_n() == 0) return;

  // Terminado o ciclo, "nenhum ou um destravado" e resposta de verdade: seguir
  // direto. Um erro de rede nunca equivale a "uma conta sem perfis", entao so
  // com SYNC_PRONTO. A pergunta e perfis_sem_escolha() e nao
  // perfis_precisa_escolher(): esta tela tambem e aberta DE PROPOSITO pelo
  // "trocar de perfil" do menu, e ali a bandeira de sessao ja esta ligada — a
  // tela se fecharia sozinha no quadro seguinte.
  if (sync_estado() == SYNC_PRONTO && perfis_sem_escolha() && pinDe < 0
#ifdef NV_TPK_NUVIO_HOME
      && !cloneEditorAberto && !cloneOpcoesAberto && !cloneApagarAberto &&
      !cloneCopiaAberto && !cloneAvisoAberto
#endif
     ) concluido = 1;
}

void perfilsel_preparar(int ligado, Uint32 agora) {
  preparando = ligado;
  preparandoDesde = agora;
}
int perfilsel_preparando(void) { return preparando; }

int perfilsel_quer_sair(void) { int v=sair; sair=0; return v; }
int perfilsel_pediu_repetir(void) { int v=repetir; repetir=0; return v; }
void perfilsel_continuar_ativo(void) {
  // O Voltar so chega aqui depois de perfis_pode_dispensar(): ha um perfil
  // gravado e ele nao esta protegido por PIN. E a mesma conclusao de uma
  // escolha explicita, para que a Home e o trailer nao fiquem em estado
  // intermediario depois de manter o perfil anterior.
  concluido = 1;
}

// --- DESENHO -----------------------------------------------------------------

// GIF NO AVATAR (issue #45). A foto de perfil pode ser um .gif subido pela
// conta, e ate aqui ele virava a primeira imagem parada — todo arquivo passa
// pelo decodificador de UM quadro. So o perfil em foco anima (gif.c segura
// UMA animacao por vez) e so no Tizen: no webOS gif_textura devolve 0 e fica
// a foto parada, a mesma regra das capas de colecao (#29).
static const ContaPerfil *gifDono;
static int    gifAnima = -1;
static GLuint gifTex;

// O circulo do perfil: soquete escuro, cor da conta por cima e, quando ha,
// a foto. Tres camadas e nao uma porque a cor precisa DIMINUIR fora do foco
// sem virar um buraco preto sobre a arte de fundo — o soquete e o que garante
// que o dimming seja igual com arte e sem arte.
static void disco(GfxRect a, const ContaPerfil *p, float f, float alfa,
                  int focado) {
  float cr = 0.12f, cg = 0.53f, cb = 0.90f;
  float vivo = 0.55f + 0.45f * f;
  GLuint foto;
  corDe(p->corHex, &cr, &cg, &cb);
  corLegivel(&cr, &cg, &cb);
  gfx_rect(a, 0, GFX_DISCO, 0, 0, 0, 0, 0.09f, 0.09f, 0.10f, alfa);
  gfx_rect(a, 0, GFX_DISCO, 0, 0, 0, 0, cr, cg, cb, vivo * alfa);
  foto = p->avatarUrl[0] ? tex_obter_larg(p->avatarUrl, a.w) : 0;
  if (focado && gif_pode_animar() && !ajustes_animacoes_reduzidas()
      && p->avatarUrl[0] && strstr(p->avatarUrl, ".gif")) {
    // O arquivo e pedido a cada quadro em que este perfil e o foco — fora
    // dele nenhum download comeca (ver a nota de gif_pode_animar em gif.h).
    const char *arq = tex_arquivo(p->avatarUrl);
    if (gifDono != p) { gifDono = p; gifAnima = -1; gifTex = 0; gif_parar(); }
    if (gifAnima < 0 && arq) gifAnima = gif_animado(arq);
    if (arq && gifAnima > 0) {
      // A cada desenho: o relogio e de gif.c, e sem quadro vencido a chamada
      // nao sobe nada (1.4.7; o passo de 67 ms prendia o GIF a 15 fps).
      GLuint m = gif_textura(arq, (int)a.w);
      if (m) gifTex = m;
      if (gifTex) foto = gifTex;
    }
  }
  if (foto) {
    // Both decoders preserve the source aspect; share the static cover crop (#621).
    gfx_tex_aspect_atual = tex_aspecto(p->avatarUrl);
    gfx_rect(a, foto, GFX_AVATAR, 0, 0, 0, 0, 1, 1, 1, vivo * alfa);
    gfx_tex_aspect_atual = 0;
  } else {
    char ini[8];
    TxtLinha l;
    inicialDe(p->nome, ini, sizeof ini);
    l = txt_linha(a.w >= 230.0f ? TXT_TITULO1 : TXT_TITULO2, ini, 255, 255, 255, 255);
    txt_desenhar_alpha(l, a.x + (a.w - l.w) * 0.5f, a.y + (a.h - l.h) * 0.5f,
                       (0.80f + 0.20f * f) * alfa);
  }
}

// Brilho da cor do perfil atras do circulo focado. Aneis concentricos de alpha
// baixo em vez de um degrade: o shader nao tem um, e a alternativa (um disco
// grande e translucido) mostra a propria borda. Com PS_HALO_ALFA por anel o
// degrau entre um e o outro fica abaixo do que se ve numa TV.
static void halo(GfxRect a, const ContaPerfil *p, float f) {
  float cr = 0.12f, cg = 0.53f, cb = 0.90f;
  int i;
  if (f <= 0.02f) return;
  corDe(p->corHex, &cr, &cg, &cb);
  corLegivel(&cr, &cg, &cb);
  // UMA LUZ DIFUSA na cor do perfil, e nao os aneis concentricos ("tira esse
  // overlay em volta dos perfis", dono, 21/09/2026): a mancha de queda radial
  // do GFX_SOMBRA, do dobro do avatar, so acende com o foco.
  { float cresce = a.w * 1.1f;
    GfxRect r = { a.x - cresce * 0.5f, a.y - cresce * 0.5f, a.w + cresce, a.h + cresce };
    gfx_rect(r, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, cr, cg, cb, 0.45f * f);
    return; }
  for (i = PS_HALO_N; i >= 1; i--) {
    float k = PS_HALO_ATE * (float)i / (float)PS_HALO_N * f;
    float cresce = a.w * k;
    GfxRect r = { a.x - cresce * 0.5f, a.y - cresce * 0.5f, a.w + cresce, a.h + cresce };
    gfx_rect(r, 0, GFX_DISCO, 0, 0, 0, 0, cr, cg, cb, PS_HALO_ALFA * f);
  }
}

// O INDICADOR DE CARREGAMENTO sobre o avatar escolhido: o mesmo anel de doze
// pontos do player (anelCarregando), num veu escuro para ler sobre qualquer
// foto. Com animacoes reduzidas os pontos ficam parados e so o brilho pulsa —
// continua dizendo "esperando" sem movimento de giro.
static void giro(GfxRect av, Uint32 agora, float alfa, int reduzida) {
  float cx = av.x + av.w * 0.5f, cy = av.y + av.h * 0.5f;
  float raio = av.w * 0.24f, ponto = av.w * 0.05f;
  float t = (float)(agora - preparandoDesde);
  float giroAng = reduzida ? 0.0f : t * 0.006f;
  float pulso = reduzida ? 0.75f + 0.25f * sinf(t * 0.004f) : 1.0f;
  float ar, ag, ab;
  int k;
  if (ponto < 6.0f) ponto = 6.0f;
  gfx_rect(av, 0, GFX_DISCO, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.70f * alfa);
  ajustes_acento(&ar, &ag, &ab);
  for (k = 0; k < 12; k++) {
    float ang = k * 6.2831853f / 12.0f + giroAng;
    float br = .18f + .82f * k / 11.0f;
    GfxRect pt = { cx + cosf(ang) * raio - ponto * 0.5f,
                   cy + sinf(ang) * raio - ponto * 0.5f, ponto, ponto };
    gfx_cor(pt, .5f, ar, ag, ab, br * pulso * alfa);
  }
}

static void desenhaFundo(void) {
  GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
  // Com o mural (Ajustes, AJ_PS_FUNDO ligado) a tela e preto real e o mural e
  // o unico fundo; perfis sem catalogo ainda recebem particulas. Desligado, o
  // fundo e o das listras do login (1.7.2) — a mesma familia da abertura.
  if (ajustes_ps_fundo() == 1 && login_fundo_desenhar(1.0f)) return;
  gfx_cor(tela, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

static TxtLinha pinTitulo(const char *nome) {
  char t[128];
#ifdef NV_TPK_NUVIO_HOME
  // headingConfirm / headingSet / headingUnlock / headingVerifyChange /
  // headingVerifyRemove (PROFILE_PIN_TEXT).
  if (pinMudar) snprintf(t, sizeof t, "%s", clone01PinTituloMudar(nome));
  else if (pinRemover) snprintf(t, sizeof t, "%s", clone01PinTituloRemover(nome));
  else if (pinApagar) snprintf(t, sizeof t, "%s", clone01PinTituloApagar(nome));
  else if (pinSetEtapa == 2) snprintf(t, sizeof t, "%s", clone01PinTituloConfirmar());
  else if (pinSetEtapa == 1) snprintf(t, sizeof t, "%s", clone01PinTituloCriar(nome));
  else snprintf(t, sizeof t, "%s", clone01PinTitulo(nome));
#else
  snprintf(t, sizeof t, i18n("PIN de %s"), nome && nome[0] ? nome : i18n("perfil"));
#endif
#ifdef NV_TOUCH_UI
  if (layout_modo_mobile()) return txt_linha_corta(TXT_TITULO3, t, 255, 255, 255, 255, fmaxf(1.0f, NV_TELA_W - 96.0f));
#endif
  return txt_linha(TXT_TITULO3, t, 255, 255, 255, 255);
}

static void desenhaPin(void) {
  static const char *ROT[PS_TECLA_COLS * PS_TECLA_LINS] =
#ifdef NV_TPK_NUVIO_HOME
    // Official bottom row: delete, 0, empty (components-04.css).
    { "1","2","3", "4","5","6", "7","8","9", "←","0","" };
#else
    { "1","2","3", "4","5","6", "7","8","9", "","0","←" };
#endif
  const ContaPerfil *p = perfis_item(pinDe);
  float largura = PS_TECLA_COLS * PS_TECLA + (PS_TECLA_COLS - 1) * PS_TECLA_GAP;
  float x0 = (NV_TELA_W - largura) * 0.5f;
  float y0 = 540.0f;
  float a = animPin;
  int i;
  size_t n = strlen(pin), mostrar;
  // PIN e uma camada modal: toque no fundo nao pode escolher outro perfil.
  ponteiro_camada();
  ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);

  { GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
    gfx_cor(tela, 0.0f, 0.02f, 0.02f, 0.025f, 0.88f * a); }
  if (!p) return;

#ifdef NV_TPK_NUVIO_HOME
  // Official profile-pin overlay (components-04.css).  The web app lays out
  // the heading, 236px box row, support line, keypad and hints as one centred
  // stack.  Keep that stack intact here instead of squeezing the row into the
  // old native dot-only positions; the latter clipped the keypad and made the
  // focus state impossible to read on a 1080p TV.
  { TxtLinha titulo = pinTitulo(p->nome);
    // Methods-06 error slots + the set-mode copy (10.12); the line is muted
    // while an operation runs or no error is showing.
    TxtLinha suporte = txt_linha(TXT_BODY, clone01PinSuporteLinha(),
                                  (verificando || pinGravando || !pinRede && !pinErrado) ? 200 : 255,
                                  (verificando || pinGravando || !pinRede && !pinErrado) ? 202 : 142,
                                  (verificando || pinGravando || !pinRede && !pinErrado) ? 210 : 142,
                                  255);
    // The forgot hint belongs to the single-entry (verify) modes only; the
    // two-entry set flow omits it (render-pin-overlay isSingleEntryMode).
    TxtLinha esqueci = txt_linha(TXT_BODY, clone01PinEsqueci(), 170, 175, 185, 255);
    TxtLinha voltar = txt_linha(TXT_BODY, clone01PinVoltar(), 170, 175, 185, 255);
    int unica = !pinSetEtapa;
    float total = (float)titulo.h + CLONE01_PIN_BOX_TOP + CLONE01_PIN_BOX_H
                + CLONE01_PIN_SUPPORT_TOP + (float)suporte.h + CLONE01_PIN_KEYPAD_TOP
                + (float)(PS_TECLA_LINS * PS_TECLA_ALT
                          + (PS_TECLA_LINS - 1) * PS_TECLA_GAP)
                + (unica ? CLONE01_PIN_FORGOT_TOP + (float)esqueci.h : 0.0f)
                + CLONE01_PIN_BACK_TOP + (float)voltar.h;
    float topo = (NV_TELA_H - total) * 0.5f;
    float boxY, suporteY, padY, esqueciY, voltarY;
    float deslocamento = clone01PinTremorX(pinTremor);
    size_t n = strlen(pin);
    int erro = pinErrado || pinRede;
    int k;
    if (topo < 20.0f) topo = 20.0f;
    boxY = topo + (float)titulo.h + CLONE01_PIN_BOX_TOP;
    suporteY = boxY + CLONE01_PIN_BOX_H + CLONE01_PIN_SUPPORT_TOP;
    padY = suporteY + (float)suporte.h + CLONE01_PIN_KEYPAD_TOP;
    esqueciY = padY + (float)(PS_TECLA_LINS * PS_TECLA_ALT
                              + (PS_TECLA_LINS - 1) * PS_TECLA_GAP)
             + (unica ? CLONE01_PIN_FORGOT_TOP : 0.0f);
    voltarY = esqueciY + (unica ? (float)esqueci.h : 0.0f) + CLONE01_PIN_BACK_TOP;

    txt_desenhar_alpha(titulo, (NV_TELA_W - titulo.w) * 0.5f, topo, a);

    // Error state colors every box; otherwise filled boxes get a white dot,
    // the active box gets a 4px white border and the remaining boxes keep the
    // 2px translucent border from .profile-pin-box.
    for (k = 0; k < CLONE01_PIN_BOX_N; k++) {
      GfxRect b = { clone01PinBoxX((float)k) + deslocamento, boxY,
                    CLONE01_PIN_BOX_W, CLONE01_PIN_BOX_H };
      int ativo = clone01PinBoxAtiva(k, n, erro, verificando);
      float borda = clone01PinBoxBorda(k, n, erro, verificando);
      float br = 1.0f, bg = 1.0f, bb = 1.0f, ba = 0.0f;
      if (erro) {
        br = 49.0f / 255.0f; bg = 24.0f / 255.0f; bb = 24.0f / 255.0f; ba = 0.76f;
      } else if (ativo) {
        ba = 0.04f;
      } else if (k < (int)n) {
        ba = 0.07f;
      }
      if (ba > 0.0f) gfx_cor(b, CLONE01_PIN_BOX_RADIUS, br, bg, bb, ba * a);
      if (erro) gfx_anel_fora(b, CLONE01_PIN_BOX_RADIUS, 0.0f, borda,
                               0.89f, 0.36f, 0.36f, a);
      else gfx_anel_fora(b, CLONE01_PIN_BOX_RADIUS, 0.0f, borda,
                         1.0f, 1.0f, 1.0f, (ativo ? 1.0f : 0.72f) * a);
      if (k < (int)n) {
        GfxRect d = { b.x + (b.w - 32.0f) * 0.5f,
                      b.y + (b.h - 32.0f) * 0.5f, 32.0f, 32.0f };
        gfx_cor(d, 0.5f, erro ? 0.89f : 1.0f, erro ? 0.36f : 1.0f,
                erro ? 0.36f : 1.0f, 0.96f * a);
      }
      if (clone01PinCursorVisivel(n, erro, verificando) && ativo) {
        GfxRect c = { b.x + (b.w - CLONE01_PIN_CURSOR_W) * 0.5f,
                      b.y + (b.h - CLONE01_PIN_CURSOR_H) * 0.5f,
                      CLONE01_PIN_CURSOR_W, CLONE01_PIN_CURSOR_H };
        gfx_cor(c, 0.5f, 1.0f, 1.0f, 1.0f,
                clone01PinCursorAlpha() * a);
      }
    }

    txt_desenhar_alpha(suporte, (NV_TELA_W - suporte.w) * 0.5f, suporteY, a);

    for (k = 0; k < PS_TECLA_COLS * PS_TECLA_LINS; k++) {
      int col = k % PS_TECLA_COLS, lin = k / PS_TECLA_COLS;
      GfxRect r = { (NV_TELA_W - (PS_TECLA_COLS * PS_TECLA
                                  + (PS_TECLA_COLS - 1) * PS_TECLA_GAP)) * 0.5f
                    + col * (PS_TECLA + PS_TECLA_GAP),
                    padY + lin * (PS_TECLA_ALT + PS_TECLA_GAP),
                    PS_TECLA, PS_TECLA_ALT };
      int f = (k == pinFoco && !verificando);
      TxtLinha l;
      if (k == PS_PIN_VAZIO) continue;
      if (pinDe >= 0 && !verificando && !preparando)
        ponteiro_alvo(r.x, r.y, r.w, r.h, pinFocar, NULL, k, pinDe);
      if (f) {
        gfx_cor(r, PS_TECLA_RAIO, NV_COR_FOCO_R, NV_COR_FOCO_G, NV_COR_FOCO_B, a);
        { float ar, ag, ab; ajustes_acento(&ar, &ag, &ab);
          gfx_anel_fora(r, PS_TECLA_RAIO, 0.0f, NV_ANEL_FOCO, ar, ag, ab, a); }
      } else gfx_cor(r, PS_TECLA_RAIO, 1.0f, 1.0f, 1.0f, 0.09f * a);
      if (k == PS_PIN_APAGAR) {
        // Official delete key is the backspace glyph, not a left arrow.
        float ig = 30.0f;
        gfx_icone((GfxRect){ r.x + (r.w - ig) * .5f, r.y + (r.h - ig) * .5f, ig, ig },
                  "aj_delete", f ? 1.0f : 214.0f / 255.0f,
                  f ? 1.0f : 216.0f / 255.0f, f ? 1.0f : 224.0f / 255.0f, a);
        continue;
      }
      l = txt_linha(PS_TECLA_TXT, ROT[k], f ? 255 : 214, f ? 255 : 216,
                    f ? 255 : 224, 255);
      txt_desenhar_alpha(l, r.x + (r.w - l.w) * 0.5f,
                         r.y + (r.h - l.h) * 0.5f, a);
    }
    if (unica) txt_desenhar_alpha(esqueci, (NV_TELA_W - esqueci.w) * 0.5f, esqueciY, a);
    txt_desenhar_alpha(voltar, (NV_TELA_W - voltar.w) * 0.5f, voltarY, a);
  }
  return;
#endif

  // Quem esta sendo destravado, com a cara dele. Sem o avatar aqui o teclado
  // pode ser o de qualquer perfil, e num teclado numerico nao ha nada na tela
  // que diga de quem e a fechadura.
  { GfxRect av = { (NV_TELA_W - 132.0f) * 0.5f, 176.0f, 132.0f, 132.0f };
    disco(av, p, 1.0f, a, 1); }

  { TxtLinha l = pinTitulo(p->nome);
    txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, 344.0f, a); }

  // Pontos, nunca os digitos: alguem passando na sala nao precisa ler o PIN.
  // Discos e nao asteriscos — o '*' da fonte fica na ALTURA DAS MAIUSCULAS, ou
  // seja flutuando no alto da linha, e a fila lia como sujeira em vez de senha.
  mostrar = n > 4 ? n : 4;
  if (mostrar > PS_PIN_MAX) mostrar = PS_PIN_MAX;
#ifdef NV_TPK_NUVIO_HOME
  { float total = (float)mostrar * PS_PONTO_PASSO - (PS_PONTO_PASSO - PS_PONTO);
    float px = (NV_TELA_W - total) * 0.5f;
    size_t k;
    float dr, dg, db;
    clone01PinDotCor(pinErrado || pinRede, &dr, &dg, &db);
    for (k = 0; k < mostrar; k++) {
      GfxRect d = { px + (float)k * PS_PONTO_PASSO, 434.0f, PS_PONTO, PS_PONTO };
      gfx_rect(d, 0, GFX_DISCO, 0, 0, 0, 0, dr, dg, db, (k < n ? 0.96f : 0.20f) * a);
    }
    if (clone01PinCursorVisivel(n, pinErrado || pinRede, verificando)) {
      GfxRect c = { clone01PinCursorX(px, n), 405.0f, CLONE01_PIN_CURSOR_W, CLONE01_PIN_CURSOR_H };
      gfx_rect(c, 0, GFX_DISCO, 0, 0, 0, 0, 1, 1, 1, 0.90f * a);
    } }
#else
  { float total = (float)mostrar * PS_PONTO_PASSO - (PS_PONTO_PASSO - PS_PONTO);
    float px = (NV_TELA_W - total) * 0.5f;
    // Wrong PIN: the dots shake sideways and settle (decaying sine, 0.4 s).
    if (pinTremor > 0.0f) px += sinf(pinTremor * 50.0f) * 18.0f * (pinTremor / 0.40f);
    size_t k;
    for (k = 0; k < mostrar; k++) {
      GfxRect d = { px + (float)k * PS_PONTO_PASSO, 434.0f, PS_PONTO, PS_PONTO };
      gfx_rect(d, 0, GFX_DISCO, 0, 0, 0, 0, 1, 1, 1, (k < n ? 0.96f : 0.20f) * a);
    } }
#endif

  { const char *aviso = NULL;
    int cr = 236, cg = 108, cb = 108;
#ifdef NV_TPK_NUVIO_HOME
    cr = 200; cg = 202; cb = 210;
    if (verificando)      aviso = clone01PinVerificando();
    else if (pinRede)     { aviso = clone01PinFalha(); cr = 255; cg = 142; cb = 142; }
    else if (pinErrado)   { aviso = clone01PinErro(); cr = 255; cg = 142; cb = 142; }
    else                  aviso = clone01PinSuporte();
#else
    if (verificando)   { aviso = "verificando…"; cr = 200; cg = 202; cb = 210; }
    else if (pinRede)  { aviso = "Sem conexão. Tente novamente."; cg = 150; cb = 150; }
    else if (pinErrado){ aviso = "PIN incorreto"; }
#endif
    if (aviso) {
      TxtLinha l = txt_linha(TXT_BODY, aviso, cr, cg, cb, 255);
      txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, 486.0f, a);
    } }

  for (i = 0; i < PS_TECLA_COLS * PS_TECLA_LINS; i++) {
    int col = i % PS_TECLA_COLS, lin = i / PS_TECLA_COLS;
    GfxRect r = { x0 + col * (PS_TECLA + PS_TECLA_GAP),
                  y0 + lin * (PS_TECLA_ALT + PS_TECLA_GAP), PS_TECLA, PS_TECLA_ALT };
    int f = (i == pinFoco && !verificando);
    if (i == PS_PIN_VAZIO) continue;
    if (pinDe >= 0 && !verificando && !preparando)
      ponteiro_alvo(r.x, r.y, r.w, r.h, pinFocar, NULL, i, pinDe);
    TxtLinha l;
    // FOCO EM SUPERFICIE: fundo ESCURO (--focus-bg #303030) com texto branco e
    // o anel de 4px por fora. Esta tela fazia o contrario — pilula branca com
    // texto preto —, que e exatamente o padrao que a nota de NV_COR_FOCO em
    // layout.h descreve como o errado e manda nao repetir.
    if (f) {
      gfx_cor(r, PS_TECLA_RAIO, NV_COR_FOCO_R, NV_COR_FOCO_G, NV_COR_FOCO_B, a);
      float ar, ag, ab; ajustes_acento(&ar, &ag, &ab);
      gfx_anel_fora(r, PS_TECLA_RAIO, 0.0f, NV_ANEL_FOCO, ar, ag, ab, a);
    } else {
      gfx_cor(r, PS_TECLA_RAIO, 1.0f, 1.0f, 1.0f, 0.09f * a);
    }
    l = txt_linha(PS_TECLA_TXT, ROT[i], f ? 255 : 214, f ? 255 : 216, f ? 255 : 224, 255);
    txt_desenhar_alpha(l, r.x + (r.w - l.w) * 0.5f, r.y + (r.h - l.h) * 0.5f, a);
  }
#ifdef NV_TPK_NUVIO_HOME
  // Official unlock-only hints below the keypad (components-04.css).
  { TxtLinha l = txt_linha(TXT_BODY, clone01PinEsqueci(), 170, 175, 185, 255);
    txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, 900.0f, a);
    l = txt_linha(TXT_BODY, clone01PinVoltar(), 170, 175, 185, 255);
    txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, PS_DICA_Y, a); }
#endif
}

#ifdef NV_TPK_NUVIO_HOME
static void cloneEditorFocarAlvo(int kind, int index) {
  if (!cloneEditorAberto) return;
  // A disabled submit button cannot take focus (official is-disabled markup).
  if (kind == CLONE01_EDITOR_SUBMIT && !cloneEditorLayout.canSubmit) return;
  cloneEditorFoco = clone01EditorFocus((Clone01EditorFocusKind)kind, index);
}

static void cloneEditorAtivarAlvo(int kind, int index) {
  if (!cloneEditorAberto) return;
  if (kind == CLONE01_EDITOR_SUBMIT && !cloneEditorLayout.canSubmit) return;
  if (criarGravando) return;
  cloneEditorFoco = clone01EditorFocus((Clone01EditorFocusKind)kind, index);
  if (kind == CLONE01_EDITOR_SUBMIT) cloneEditorSubmeter();
  else if (kind == CLONE01_EDITOR_CANCEL) cloneEditorFechar();
  else if (kind == CLONE01_EDITOR_NAME) teclado_abrir_com(
      "Profile name", "Enter a name for this profile.", 20, NULL, cloneEditorNome);
  else if (kind == CLONE01_EDITOR_TAB_AVATAR || kind == CLONE01_EDITOR_TAB_BACKGROUND)
    cloneEditorLayout.backgroundTab = kind == CLONE01_EDITOR_TAB_BACKGROUND;
  else if (kind == CLONE01_EDITOR_COPY)
    cloneCopiaAbrirSetup();
}

static void cloneEditorDesenha(Uint32 agora, float a) {
  const ContaPerfil *p = perfis_item(cloneEditorSlot);
#ifdef NV_TPK_NUVIO_HOME
  // Create mode previews the mold (default colour, no avatar) — the card
  // the RPC would make (Methods-02 renderEditorOverlay create branch).
  if (cloneEditorCriar) p = &cloneEditorMolde;
#endif
  const float vw = NV_TELA_W;
  const float vh = NV_TELA_H;
  const float panelW = clone01EditorPanelW(vw);
  const float pad = clone01EditorPad(vw);
  const float radius = clone01EditorRadius(vw);
  const float previewW = clone01EditorPreviewW(vw);
  const float bodyH = clone01EditorBodyH(vw);
  const float panelH = fminf(vh * 0.96f, pad * 2.0f + 72.0f + 48.0f + bodyH);
  const float panelX = (vw - panelW) * 0.5f;
  const float panelY = (vh - panelH) * 0.5f;
  const float headerY = panelY + pad;
  const float bodyY = headerY + 72.0f + 48.0f;
  const float bodyX = panelX + pad;
  const float leftX = bodyX + CLONE01_EDITOR_PREVIEW_PAD_X;
  const float innerW = clone01EditorPreviewInnerW(vw);
  const float dividerX = clone01EditorDividerX(vw);
  const float pickerX = clone01EditorPickerX(vw);
  const float pickerW = clone01EditorPickerW(vw);
  int k;
  TxtLinha l;
  (void)agora;
  if (!p) return;

  ponteiro_camada();
  gfx_cor((GfxRect){0, 0, vw, vh}, 0.0f, 0.0f, 0.0f, 0.0f, 0.72f * a);
  gfx_cor((GfxRect){panelX, panelY, panelW, panelH}, radius,
          0.075f, 0.08f, 0.09f, 0.99f * a);
  gfx_anel_fora((GfxRect){panelX, panelY, panelW, panelH}, radius,
                0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.12f * a);

  l = txt_linha(TXT_TITULO3,
#ifdef NV_TPK_NUVIO_HOME
                // Methods-02:14 — editorTitle "Edit" / "Create Profile".
                cloneEditorCriar ? "Create Profile" : "Edit",
#else
                "Edit",
#endif
                245, 246, 250, 255);
  txt_desenhar_alpha(l, leftX, headerY + 4.0f, a);
  l = txt_linha(TXT_HEADLINE, p->nome, 255, 255, 255, 255);
  txt_desenhar_alpha(l, leftX, headerY + 40.0f, a);
#ifdef NV_TPK_NUVIO_HOME
  // The refusal of a create RPC stays in the overlay with the typed name
  // (the native create answers before the list grows, so there is no
  // official optimistic-close copy to reuse).
  if (cloneEditorErro[0]) {
    l = txt_linha(TXT_CAPTION, cloneEditorErro, 240, 128, 128, 255);
    txt_desenhar_alpha(l, leftX, headerY + 40.0f + (float)l.h + 4.0f, a);
  }
#endif

  // Header submit button: components-05.css .profile-editor-header
  // .profile-overlay-button — padding min(0.94vw,18px) x min(2.29vw,44px),
  // radius min(1.15vw,22px).  Disabled treatment (.is-disabled): 4% white
  // fill, plain border, #4d4d4d text.
  l = txt_linha(TXT_BODY,
#ifdef NV_TPK_NUVIO_HOME
                // Methods-02:15 — editorButtonLabel "Save" / "Create";
                // "Creating…" is the in-flight state of the native
                // server-first create (submitEditor awaits optimistically
                // closed on the web).
                criarGravando ? (cloneEditorCriar ? "Creating…" : "Saving…")
                              : (cloneEditorCriar ? "Create" : "Save"),
#else
                "Save",
#endif
                cloneEditorLayout.canSubmit ? 238 : 77,
                cloneEditorLayout.canSubmit ? 240 : 77,
                cloneEditorLayout.canSubmit ? 245 : 77, 255);
  {
    const float saveW = l.w + 88.0f, saveH = l.h + 36.0f;
    const float saveX = panelX + panelW - pad - saveW;
    const float saveY = headerY + 2.0f;
    const GfxRect save = { saveX, saveY, saveW, saveH };
    if (cloneEditorLayout.canSubmit)
      gfx_cor(save, 22.0f / saveH, 0.12f, 0.13f, 0.15f, 0.42f * a);
    else
      gfx_cor(save, 22.0f / saveH, 1.0f, 1.0f, 1.0f, 0.04f * a);
    gfx_anel_fora(save, 22.0f / saveH, 0.0f,
                  cloneEditorFoco.kind == CLONE01_EDITOR_SUBMIT ? 4.0f : 1.0f,
                  1.0f, 1.0f, 1.0f,
                  (cloneEditorLayout.canSubmit ? 0.72f : 0.12f) * a);
    txt_desenhar_alpha(l, save.x + (save.w - l.w) * 0.5f,
                       save.y + (save.h - l.h) * 0.5f, a);
    if (!preparando && cloneEditorLayout.canSubmit)
      ponteiro_alvo(save.x, save.y, save.w, save.h,
                    cloneEditorFocarAlvo, cloneEditorAtivarAlvo,
                    CLONE01_EDITOR_SUBMIT, 0);
  }

  // Left preview column (components-04.css .profile-editor-preview): 104px
  // top / 48px side padding, 36px flex gap, children centered on the column.
  {
    const float avS = clone01EditorAvatar(vw);
    float py = bodyY + CLONE01_EDITOR_PREVIEW_PAD_TOP;
    GfxRect av = { leftX + (innerW - avS) * 0.5f, py, avS, avS };
    disco(av, p, 1.0f, a, 1);
    py = av.y + av.h + CLONE01_EDITOR_PREVIEW_GAP;
    l = txt_linha(TXT_HEADLINE, cloneEditorNome[0] ? cloneEditorNome : "Profile name",
                  cloneEditorNome[0] ? 255 : 154, cloneEditorNome[0] ? 255 : 162,
                  cloneEditorNome[0] ? 255 : 172, 255);
    txt_desenhar_alpha(l, leftX + (innerW - l.w) * 0.5f, py, a);
    py += l.h + CLONE01_EDITOR_PREVIEW_GAP;

    { // .profile-editor-field-shell: full inner width (464px at 1920), 28px
      // padding, radius 26, 2px border; focus-within adds the 4px ring.  The
      // input text is its own TXT_G30M line (official 30px) and the shell
      // height comes from the official 36px line box, not from these glyphs.
      TxtLinha campoL = txt_linha(TXT_G30M,
                                  cloneEditorNome[0] ? cloneEditorNome : "Profile name",
                                  cloneEditorNome[0] ? 245 : 160,
                                  cloneEditorNome[0] ? 246 : 170,
                                  cloneEditorNome[0] ? 250 : 180, 255);
      GfxRect field = { leftX, py, innerW, clone01EditorFieldH() };
      gfx_cor(field, CLONE01_EDITOR_FIELD_RADIUS / field.h, 1.0f, 1.0f, 1.0f,
              cloneEditorFoco.kind == CLONE01_EDITOR_NAME ? 0.12f : 0.06f);
      gfx_anel_fora(field, CLONE01_EDITOR_FIELD_RADIUS / field.h, 0.0f,
                    cloneEditorFoco.kind == CLONE01_EDITOR_NAME
                      ? 4.0f : CLONE01_EDITOR_FIELD_BORDER,
                    1.0f, 1.0f, 1.0f, 0.72f * a);
      txt_desenhar_alpha(campoL, field.x + CLONE01_EDITOR_FIELD_PAD,
                         field.y + (field.h - campoL.h) * 0.5f, a);
      if (!preparando) ponteiro_alvo(field.x, field.y, field.w, field.h,
                                     cloneEditorFocarAlvo, cloneEditorAtivarAlvo,
                                     CLONE01_EDITOR_NAME, 0);
      py = field.y + field.h + CLONE01_EDITOR_PREVIEW_GAP;
    }

    if (cloneEditorCriar && cloneEditorLayout.hasCopy) {
      // Create-only "Copy settings from" button (Methods-02:117-123): the
      // label on the left, the chosen source (or "Start fresh") on the
      // right, between the name field and Cancel.
      const ContaPerfil *fonte = clone01PerfilPorIndice(cloneEditorCopiaFonte);
      TxtLinha rotL = txt_linha(TXT_G30M, "Copy settings from", 238, 240, 245, 255);
      TxtLinha valL = txt_linha(TXT_G30M, fonte ? fonte->nome : "Start fresh",
                                238, 240, 245, 255);
      GfxRect copiaBtn = { leftX, py, innerW, clone01EditorBotaoH() };
      gfx_cor(copiaBtn, CLONE01_EDITOR_BTN_RADIUS / copiaBtn.h,
              1.0f, 1.0f, 1.0f, 0.06f * a);
      gfx_anel_fora(copiaBtn, CLONE01_EDITOR_BTN_RADIUS / copiaBtn.h, 0.0f,
                    cloneEditorFoco.kind == CLONE01_EDITOR_COPY ? 4.0f : 1.0f,
                    1.0f, 1.0f, 1.0f, 0.72f * a);
      txt_desenhar_alpha(rotL, leftX + CLONE01_EDITOR_FIELD_PAD,
                         copiaBtn.y + (copiaBtn.h - rotL.h) * 0.5f, a);
      txt_desenhar_alpha(valL,
                         copiaBtn.x + copiaBtn.w - CLONE01_EDITOR_FIELD_PAD - valL.w,
                         copiaBtn.y + (copiaBtn.h - valL.h) * 0.5f, a);
      if (!preparando) ponteiro_alvo(copiaBtn.x, copiaBtn.y, copiaBtn.w, copiaBtn.h,
                                     cloneEditorFocarAlvo, cloneEditorAtivarAlvo,
                                     CLONE01_EDITOR_COPY, 0);
      py = copiaBtn.y + copiaBtn.h + CLONE01_EDITOR_PREVIEW_GAP;
    }

    { // .profile-editor-preview [data-action="cancel-editor"] { width: 100% }:
      // a full-width overlay button following the flex gap, not pinned to the
      // body bottom; label is its own TXT_G30M line, height from the official
      // 36px line box plus 24px padding and 1px border.
      TxtLinha cancelL = txt_linha(TXT_G30M, "Cancel", 238, 240, 245, 255);
      GfxRect cancel = { leftX, py, innerW, clone01EditorBotaoH() };
      gfx_cor(cancel, CLONE01_EDITOR_BTN_RADIUS / cancel.h,
              1.0f, 1.0f, 1.0f, 0.06f * a);
      gfx_anel_fora(cancel, CLONE01_EDITOR_BTN_RADIUS / cancel.h, 0.0f,
                    cloneEditorFoco.kind == CLONE01_EDITOR_CANCEL ? 4.0f : 1.0f,
                    1.0f, 1.0f, 1.0f, 0.72f * a);
      txt_desenhar_alpha(cancelL, cancel.x + (cancel.w - cancelL.w) * 0.5f,
                         cancel.y + (cancel.h - cancelL.h) * 0.5f, a);
      if (!preparando) ponteiro_alvo(cancel.x, cancel.y, cancel.w, cancel.h,
                                     cloneEditorFocarAlvo, cloneEditorAtivarAlvo,
                                     CLONE01_EDITOR_CANCEL, 0);
    }
  }

  // .profile-editor-divider: 2px wide, 640px tall, 68px below the body top,
  // 36px after the preview column and 36px before the picker pane.
  gfx_cor((GfxRect){dividerX, bodyY + CLONE01_EDITOR_DIVIDER_TOP,
                    CLONE01_EDITOR_DIVIDER_W, CLONE01_EDITOR_DIVIDER_H},
          0.0f, 1.0f, 1.0f, 1.0f, 0.12f * a);

  // Picker pane (components-05.css .profile-editor-picker-pane): flex column
  // with 24px gaps, children centered on the pane.
  {
    float py = bodyY;
    if (cloneEditorLayout.hasTabs) {
      // .profile-editor-tabs: centered row, 16px gap, 8px bottom padding.
      const char *tabs[2] = { "Avatar", "Background" };
      GfxRect tab;
      l = txt_linha(TXT_BODY, "Background", 236, 238, 244, 255);
      tab.w = l.w + 72.0f;
      tab.h = l.h + 32.0f;
      for (k = 0; k < 2; k++) {
        tab.x = pickerX
                + (pickerW - (2.0f * tab.w + CLONE01_EDITOR_ROW_GAP)) * 0.5f
                + k * (tab.w + CLONE01_EDITOR_ROW_GAP);
        tab.y = py;
        int active = (cloneEditorLayout.backgroundTab ? k == 1 : k == 0);
        gfx_cor(tab, 40.0f / tab.h, 1.0f, 1.0f, 1.0f, active ? 0.14f * a : 0.05f * a);
        gfx_anel_fora(tab, 40.0f / tab.h, 0.0f,
                      ((k == 0 && cloneEditorFoco.kind == CLONE01_EDITOR_TAB_AVATAR) ||
                       (k == 1 && cloneEditorFoco.kind == CLONE01_EDITOR_TAB_BACKGROUND)) ? 4.0f : 1.0f,
                      1.0f, 1.0f, 1.0f, 0.72f * a);
        l = txt_linha(TXT_BODY, tabs[k], 236, 238, 244, 255);
        txt_desenhar_alpha(l, tab.x + (tab.w - l.w) * 0.5f,
                           tab.y + (tab.h - l.h) * 0.5f, a);
        ponteiro_alvo(tab.x, tab.y, tab.w, tab.h, cloneEditorFocarAlvo,
                      cloneEditorAtivarAlvo,
                      k ? CLONE01_EDITOR_TAB_BACKGROUND : CLONE01_EDITOR_TAB_AVATAR, 0);
      }
      py += tab.h + CLONE01_EDITOR_ROW_PAD_B + CLONE01_EDITOR_PANE_GAP;
    }

    l = txt_linha(TXT_BODY, cloneEditorLayout.backgroundTab ? "Choose Background" : "Choose Avatar",
                  240, 242, 248, 255);
    txt_desenhar_alpha(l, pickerX + (pickerW - l.w) * 0.5f, py, a);
    py += l.h + CLONE01_EDITOR_PANE_GAP;

    if (!cloneEditorLayout.backgroundTab) {
      if (cloneEditorLayout.categoryCount > 0) {
        // Official avatar pane with no live catalog (renderEditorOverlay +
        // getAvatarCategories([]) -> ["all"]): exactly one centered "All"
        // chip — .profile-avatar-category padding 16px/36px, radius 40px —
        // whose is-selected look follows the pinned category, not focus.
        GfxRect cat;
        int sel = clone01EditorCategoriaSelecionada(cloneEditorFoco.kind,
                                                    cloneEditorFoco.index, 0);
        int foc = cloneEditorFoco.kind == CLONE01_EDITOR_CATEGORY &&
                  cloneEditorFoco.index == 0;
        l = txt_linha(TXT_CAPTION, "All", sel ? 245 : 232, sel ? 246 : 235,
                      sel ? 250 : 242, 255);
        cat.w = l.w + 72.0f;
        cat.h = l.h + 32.0f;
        cat.x = pickerX + (pickerW - cat.w) * 0.5f;
        cat.y = py;
        gfx_cor(cat, 40.0f / cat.h, 1.0f, 1.0f, 1.0f, (sel ? 0.14f : 0.06f) * a);
        gfx_anel_fora(cat, 40.0f / cat.h, 0.0f, foc ? 4.0f : 1.0f,
                      1.0f, 1.0f, 1.0f, 0.72f * a);
        txt_desenhar_alpha(l, cat.x + (cat.w - l.w) * 0.5f,
                           cat.y + (cat.h - l.h) * 0.5f, a);
        ponteiro_alvo(cat.x, cat.y, cat.w, cat.h, cloneEditorFocarAlvo,
                      cloneEditorAtivarAlvo, CLONE01_EDITOR_CATEGORY, 0);
        py += cat.h + CLONE01_EDITOR_ROW_PAD_B + CLONE01_EDITOR_PANE_GAP;
      }
      if (cloneEditorLayout.avatarCount <= 0) {
        // .profile-editor-avatar-empty: a full-pane 188px card, radius 20,
        // 1px border, tertiary copy; the centered hint below is the official
        // profile_avatar_focus_hint text (24px pane gap + 8px margin-top).
        GfxRect vazio = { pickerX, py, pickerW, CLONE01_EDITOR_EMPTY_H };
        gfx_cor(vazio, CLONE01_EDITOR_EMPTY_RADIUS / CLONE01_EDITOR_EMPTY_H,
                0.10f, 0.105f, 0.115f, a);
        gfx_anel_fora(vazio, CLONE01_EDITOR_EMPTY_RADIUS / CLONE01_EDITOR_EMPTY_H,
                      0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.12f * a);
        l = txt_linha(TXT_CAPTION, "Choose Avatar", 150, 155, 165, 255);
        txt_desenhar_alpha(l, vazio.x + (vazio.w - l.w) * 0.5f,
                           vazio.y + (vazio.h - l.h) * 0.5f, a);
        py += vazio.h + CLONE01_EDITOR_PANE_GAP + CLONE01_EDITOR_HINT_GAP;
        l = txt_linha(TXT_CAPTION, "Focus an avatar to view its name", 150, 155, 165, 255);
        txt_desenhar_alpha(l, pickerX + (pickerW - l.w) * 0.5f, py, a);
      }
      // avatarCount > 0 needs the live catalog tiles; drawn nothing until then.
    } else {
      // .profile-editor-background-note under the pane title, then the single
      // official "Default" option (backgroundOptions id "normal") centered.
      l = txt_linha(TXT_CAPTION, "Supporter backgrounds are available with an active membership.",
                    150, 155, 165, 255);
      txt_desenhar_alpha(l, pickerX + (pickerW - l.w) * 0.5f, py, a);
      py += l.h + CLONE01_EDITOR_PANE_GAP;
      { GfxRect bg = { pickerX + (pickerW - fminf(pickerW, 260.0f)) * 0.5f, py,
                       fminf(pickerW, 260.0f), 150.0f };
        gfx_cor(bg, 0.12f, 0.10f, 0.12f, 0.15f, a);
        gfx_anel_fora(bg, 0.12f, 0.0f,
                      cloneEditorFoco.kind == CLONE01_EDITOR_BACKGROUND ? 4.0f : 1.0f,
                      1.0f, 1.0f, 1.0f, 0.72f * a);
        l = txt_linha(TXT_BODY, "Default", 232, 235, 242, 255);
        txt_desenhar_alpha(l, bg.x + (bg.w - l.w) * 0.5f,
                           bg.y + (bg.h - l.h) * 0.5f, a);
        ponteiro_alvo(bg.x, bg.y, bg.w, bg.h, cloneEditorFocarAlvo,
                      cloneEditorAtivarAlvo, CLONE01_EDITOR_BACKGROUND, 0);
      }
    }
  }
}
#endif

void perfilsel_desenhar(Uint32 agora) {
  int i, m = perfis_n();
  float d, vao, largura, x, subida, a, passo, nomeW;
  int reduzida = ajustes_animacoes_reduzidas();

  ponteiro_camada();
  ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);

  // Filmes/Luz/Projetor (psestilos) abrem pintando a tela inteira opaca: o
  // preto daqui seria um glClear coberto por outro, sem mudar um pixel.
  { int m0 = modoFundo();
    if (m0 != PS_FUNDO_FILMES && m0 != PS_FUNDO_LUZ && m0 != PS_FUNDO_PROJETOR) desenhaFundo(); }

  // A tela inteira SOBE alguns pixels ao aparecer. E o mesmo gesto do resto do
  // app (mola NV_MOLA_TELA) e o que impede a troca de login/home para esta tela
  // de ler como corte de video.
  subida = (1.0f - animEntrada) * 28.0f;
  a = animEntrada;

  // As capas sao contexto em baixa opacidade; a fileira de perfis continua
  // sendo a primeira coisa que o olhar encontra e recebe toda a legibilidade.
  // AJ_PS_FUNDO desligado: sem mural. O ajuste existia e nao era lido.
  { int modo = modoFundo();
    if (modo == PS_FUNDO_FILMES || modo == PS_FUNDO_LUZ || modo == PS_FUNDO_PROJETOR) {
      PSCena cena;
      montarCena(&cena, reduzida);
      psestilos_desenhar(&cena, modo, a * (pinDe >= 0 ? 0.30f : 1.0f));
    } else {
      float cob = modo == PS_FUNDO_ARTE ? ambDesenhar(a) : 0.0f;
      // "Profile art": where the art does not cover (no art and no avatar, or
      // still downloading) the profile's colour light shows — never the movie
      // wall, which made this option look identical to "Filmes" (#295).
      if (modo == PS_FUNDO_ARTE && cob < 0.999f) {
        PSCena cena;
        montarCena(&cena, reduzida);
        psestilos_desenhar(&cena, PS_FUNDO_LUZ,
                           a * (1.0f - cob) * (pinDe >= 0 ? 0.30f : 1.0f));
      } else if (modo != PS_FUNDO_LISTRAS && modo != PS_FUNDO_ARTE && cob < 0.999f)
        muralDesenhar(a * (1.0f - cob) * (pinDe >= 0 ? 0.30f : 1.0f), reduzida);
    } }

#ifdef NV_TPK_NUVIO_HOME
  // .profile-brand-lockup (Methods-01:240-244 renderMemberBrandWordmark):
  // the wordmark sits centered above the title, 88px tall with a 56px
  // margin (components-02.css:360-377).  The in-tree brand asset is the
  // existing horizontal Nuvio wordmark used on the experience chooser.
  { const char *caminho = logoapp_caminho(LOGO_CLASSICO, LOGO_F_HORIZONTAL);
    GLuint marca = caminho ? tex_obter_larg_qualquer(caminho, PS_HOME_MARCA_H * PS_HOME_MARCA_RAZAO) : 0;
    if (marca) {
      float mw = PS_HOME_MARCA_H * PS_HOME_MARCA_RAZAO;
      GfxRect r = { (NV_TELA_W - mw) * 0.5f, PS_HOME_MARCAS_Y + subida, mw, PS_HOME_MARCA_H };
      gfx_tex_aspect_atual = tex_aspecto(caminho);
      gfx_rect(r, marca, GFX_MARCA, 0, 0, 0, 0.0f, 1, 1, 1, a);
      gfx_tex_aspect_atual = 0.0f;
    }
  }
#endif

  { const char *rotulo =
#ifdef NV_TPK_NUVIO_HOME
      clone01Titulo();
#else
      "Quem está assistindo?";
#endif
    TxtLinha t = txt_linha(TXT_TITULO1, rotulo, 255, 255, 255, 255);
    TxtLinha sombra = txt_linha(TXT_TITULO1, rotulo, 0, 0, 0, 230);
    txt_desenhar_alpha(sombra, (NV_TELA_W - sombra.w) * 0.5f + 2.0f,
                       PS_TITULO_Y + subida + 3.0f, a * 0.78f);
    txt_desenhar_alpha(t, (NV_TELA_W - t.w) * 0.5f, PS_TITULO_Y + subida, a); }

  // Sem a marca no canto (dono, 05/10): a tela e so a pergunta e as pessoas.

  // Enquanto a lista nao chega, dizer isso. Uma tela com titulo e nada abaixo
  // le como travamento.
  if (m == 0) {
    const char *msg = sync_estado() == SYNC_FALHOU
      ? "Não foi possível carregar os perfis. OK: tentar novamente"
      : "Carregando os perfis da sua conta…";
    TxtLinha e = txt_linha(TXT_BODY, msg, 176, 179, 190, 255);
    if (!preparando && sync_estado() == SYNC_FALHOU)
      ponteiro_alvo((NV_TELA_W - e.w) * 0.5f, 450.0f + subida,
                    (float)e.w, (float)e.h + 40.0f, NULL, perfisRetentar, 0, 0);
    txt_desenhar_alpha(e, (NV_TELA_W - e.w) * 0.5f, 470.0f + subida, a);
    return;
  }

  { const char *sub =
#ifdef NV_TPK_NUVIO_HOME
      clone01Subtitulo();
#else
      "Cada perfil tem sua própria lista e seu progresso.";
#endif
    TxtLinha s = txt_linha(TXT_CALLOUT, sub, 166, 169, 180, 255);
    TxtLinha sombra = txt_linha(TXT_CALLOUT, sub, 0, 0, 0, 230);
    txt_desenhar_alpha(sombra, (NV_TELA_W - sombra.w) * 0.5f + 2.0f,
                       PS_SUB_Y + subida + 3.0f, a * 0.78f);
    txt_desenhar_alpha(s, (NV_TELA_W - s.w) * 0.5f, PS_SUB_Y + subida, a); }

  d = diametro(m);
  vao = vaoDe(m, d);
  passo = d + vao;
  nomeW = d + vao * 0.9f;
#ifdef NV_TPK_NUVIO_HOME
  // A fileira centrada inclui o cartao "Add Profile" (Methods-01 render).
  // O passo e a largura do cartao fixo + gap; o avatar vai centrado no
  // cartao, por isso a fileira anda deslocada de (cartao - avatar)/2.
  passo = clone01Passo(m);
  nomeW = (passo - vao) * 0.9f;
  largura = (float)clone01Itens(m) * passo - vao;
#else
  largura = (float)m * d + (float)(m - 1) * vao;
#endif
  x = (NV_TELA_W - largura) * 0.5f;
#ifdef NV_TPK_NUVIO_HOME
  x += ((passo - vao) - d) * 0.5f;
#endif
#ifdef NV_TOUCH_UI
  psToqueMaximo = fmaxf(0.0f, largura - (NV_TELA_W - 2.0f * NV_MARGEM_X));
  psToquePasso = passo;
  psToqueX = anim_clamp(psToqueX, 0.0f, psToqueMaximo);
  if (psToqueMaximo > 0.0f) {
    if (!psToqueLivre) {
      float esq = foco * psToquePasso, dir = esq + d, util = NV_TELA_W - 2.0f * NV_MARGEM_X;
      if (dir - psToqueX > util) psToqueX = dir - util;
      if (esq - psToqueX < 0.0f) psToqueX = esq;
    }
    x = NV_MARGEM_X - psToqueX;
    psToqueRegiao = (GfxRect){NV_MARGEM_X, PS_FILA_Y - 40.0f, NV_TELA_W - 2.0f * NV_MARGEM_X, 560.0f};
    if (!preparando && pinDe < 0) ponteiro_rolagem(psToqueRolar);
  }
#endif

  for (i = 0; i < m; i++) {
    const ContaPerfil *p = perfis_item(i);
    float f = animFoco[i];
    float px = x + (float)i * passo;
    float cresce = d * NV_FOCO_ESCALA_P * f;
    float y = PS_FILA_Y + subida;
#ifdef NV_TPK_NUVIO_HOME
    // Foco oficial: 192 -> 204 (146 -> 156 compacto), nao a mola generica
    // NV_FOCO_ESCALA_P (components-03.css:56-91).
    cresce = d * ((clone01Itens(m) >= 5 ? PS_HOME_COMP_FOCO / PS_HOME_COMPACTO
                                        : PS_HOME_AV_FOCO / PS_HOME_AVATAR) - 1.0f) * f;
    y = PS_HOME_FILA_Y + subida;
#endif
    GfxRect av = { px - cresce * 0.5f, y - cresce * 0.5f - NV_FOCO_LIFT * f,
                   d + cresce, d + cresce };
    TxtLinha nome, sombra;
    int c;
    if (!p) continue;

    halo(av, p, f);
    // ANEL CONCENTRICO, e nao um contorno pintado por cima: um disco branco
    // atras, ligeiramente maior. E o padrao que a home ja usa no avatar social,
    // e e o unico que mantem a espessura uniforme em qualquer tamanho.
    if (f > 0.02f) {
      float e = NV_ANEL_FOCO * f;
#ifdef NV_TPK_NUVIO_HOME
      // .profile-card.focused .profile-avatar-ring: border-width 6px.
      e = PS_HOME_ANEL_FOCO * f;
#endif
      gfx_rect((GfxRect){ av.x - e, av.y - e, av.w + e * 2, av.h + e * 2 },
               0, GFX_DISCO, 0, 0, 0, 0, 0.97f, 0.97f, 0.99f, f * a);
    }
    // So anima o avatar em foco, e nao quando o teclado do PIN esta por cima:
    // gif.c segura uma animacao por vez e os dois discos disputariam a textura.
    disco(av, p, f, a, i == foco && pinDe < 0);
#ifdef NV_TPK_NUVIO_HOME
    if (p->primario) clone01PrimarioDesenha(av, clone01Itens(m) >= 5, a);
#endif
    if (preparando && i == foco) giro(av, agora, a, reduzida);

    // 176 e nao 140 no estado sem foco: a nota de contraste vale a 3 m, e
    // cinza-escuro sobre quase-preto e ilegivel do sofa.
    c = 176 + (int)(79.0f * f);
    nome = txt_linha_corta(
#ifdef NV_TPK_NUVIO_HOME
        clone01NomeEstilo(m),
#else
        d >= 230.0f ? TXT_TITULO3 : TXT_HEADLINE,
#endif
                           p->nome, c, c, c + 6 > 255 ? 255 : c + 6, 255, nomeW);
    if (!preparando && pinDe < 0)
      ponteiro_alvo(av.x, av.y, av.w,
                    av.h + PS_NOME_GAP + (float)nome.h + PS_CONT_NOME_GAP + contAltura(),
                    perfilFocar, perfilAtivar, i, p->indice);
    // Pointer/touch activation is the official card click (Methods-03
    // bindEvents: click -> activateFocusedNode).  There is deliberately no
    // ponteiro_alvo_segurar here: 1.4.9 reserves the 650ms hold for remote
    // Enter (Methods-05 startPendingProfileHold), never for the pointer.
    sombra = txt_linha_corta(
#ifdef NV_TPK_NUVIO_HOME
        clone01NomeEstilo(m),
#else
        d >= 230.0f ? TXT_TITULO3 : TXT_HEADLINE,
#endif
                             p->nome, 0, 0, 0, 220, nomeW);
    txt_desenhar_alpha(sombra, px + (d - sombra.w) * 0.5f + 2.0f,
                       y + d + PS_NOME_GAP + 3.0f - NV_FOCO_LIFT * f * 0.5f,
                       a * 0.90f);
    txt_desenhar_alpha(nome, px + (d - nome.w) * 0.5f,
                       y + d + PS_NOME_GAP - NV_FOCO_LIFT * f * 0.5f, a);
#ifdef NV_TPK_NUVIO_HOME
    // CLONE-01 (photo 01): the primary profile carries a yellow PRIMARY badge.
    if (p->primario) {
      TxtLinha pri = txt_linha(TXT_CAPTION, clone01Primario(), 255, 214, 79, 255);
      txt_desenhar_alpha(pri, px + (d - pri.w) * 0.5f,
                         clone01SeloY(y + d + PS_NOME_GAP - NV_FOCO_LIFT * f * 0.5f,
                                      (float)nome.h), a);
    }
#endif

    if (p->temPin) {
      // A PALAVRA numa pilula, nao um cadeado. O emoji U+1F512 nao existe na
      // fonte embarcada e sai como retangulo vazio — a mesma armadilha que
      // gfx.h ja registra sobre o U+25B6 ("depender do glifo da fonte e
      // loteria"). Texto que a fonte tem sempre desenha.
      TxtLinha sel = txt_linha(TXT_CAPTION, "PIN", 226, 228, 236, 255);
      float sy = y + d + PS_NOME_GAP + (float)nome.h + PS_SELO_GAP
                 - NV_FOCO_LIFT * f * 0.5f;
      GfxRect pilula = { px + (d - ((float)sel.w + 32.0f)) * 0.5f, sy,
                         (float)sel.w + 32.0f, (float)sel.h + 10.0f };
      gfx_cor(pilula, NV_RAIO_PILL, 1.0f, 1.0f, 1.0f, (0.10f + 0.10f * f) * a);
      txt_desenhar_alpha(sel, pilula.x + 16.0f, pilula.y + 5.0f, a);
    }
    // O bloco "continuar" so existe para perfil sem PIN (perfilcont_de: o que
    // alguem viu e conteudo do perfil). "Nada a continuar" so quando o ajuste
    // esta ligado e o perfil e aberto.
    if (!preparando && pinDe < 0 && contQuer) {
      float cy = y + d + PS_NOME_GAP + (float)nome.h + PS_CONT_NOME_GAP
                 - NV_FOCO_LIFT * f * 0.5f;
#ifdef NV_TPK_NUVIO_HOME
      contDesenhar(i, px + d * 0.5f, cy, f, a, passo, clone01ContNada(!p->temPin));
#else
      contDesenhar(i, px + d * 0.5f, cy, f, a, passo, !p->temPin);
#endif
    }
  }

#ifdef NV_TPK_NUVIO_HOME
  // O CARTAO "ADD PROFILE" (Methods-01 renderAddProfileCard):
  // .profile-card-add — anel com fundo rgba(255,255,255,0.06) e borda
  // rgba(51,51,51,0.5), o "+" de duas barras (52x6 / 6x52) em
  // --text-tertiary #808080 (branco com foco), o rotulo "Add Profile" em
  // tertiary, e o slot do selo vazio.  Foco: o mesmo anel branco dos
  // cartoes (--focus-color #ffffff) e fundo 0.12; o cartao nao tem hold
  // (canHoldManageProfile) nem halo (nao ha cor de perfil).
  if (!preparando && pinDe < 0 && m > 0 && m < PS_HOME_MAX) {
    int j = m;
    float f = animFoco[j];
    float px = x + (float)j * passo;
    float cresce = d * ((clone01Itens(m) >= 5 ? PS_HOME_COMP_FOCO / PS_HOME_COMPACTO
                                              : PS_HOME_AV_FOCO / PS_HOME_AVATAR) - 1.0f) * f;
    float y = PS_HOME_FILA_Y + subida;
    GfxRect av = { px - cresce * 0.5f, y - cresce * 0.5f - NV_FOCO_LIFT * f,
                   d + cresce, d + cresce };
    float ph = clone01Itens(m) >= 5 ? PS_HOME_PLUS_H_COMPACTO : PS_HOME_PLUS_H;
    float pv = clone01Itens(m) >= 5 ? PS_HOME_PLUS_V_COMPACTO : PS_HOME_PLUS_V;
    int fo = f > 0.5f ? 1 : 0;
    TxtLinha nome, sombra;
    if (f > 0.02f) {
      float e = PS_HOME_ANEL_FOCO * f;
      gfx_rect((GfxRect){ av.x - e, av.y - e, av.w + e * 2, av.h + e * 2 },
               0, GFX_DISCO, 0, 0, 0, 0, 0.97f, 0.97f, 0.99f, f * a);
    }
    { float fundo = 0.06f + 0.06f * f;   // rgba(255,255,255,0.06) -> 0.12 focused
      gfx_rect(av, 0, GFX_DISCO, 0, 0, 0, 0, fundo, fundo, fundo, a); }
    gfx_anel_fora(av, 0.5f, 0.0f, 2.0f, 0.2f, 0.2f, 0.2f, 0.5f * a);
    gfx_cor((GfxRect){ px + d * 0.5f - pv * 0.5f, av.y + av.h * 0.5f - ph * 0.5f, pv, ph },
            1.5f / ph, fo ? 1.0f : 0.502f, fo ? 1.0f : 0.502f, fo ? 1.0f : 0.502f, a);
    gfx_cor((GfxRect){ px + d * 0.5f - ph * 0.5f, av.y + av.h * 0.5f - pv * 0.5f, ph, pv },
            1.5f / pv, fo ? 1.0f : 0.502f, fo ? 1.0f : 0.502f, fo ? 1.0f : 0.502f, a);
    nome = txt_linha_corta(clone01NomeEstilo(m), clone01Adicionar(),
                           fo ? 255 : 128, fo ? 255 : 128, fo ? 255 : 128, 255,
                           nomeW);
    sombra = txt_linha_corta(clone01NomeEstilo(m), clone01Adicionar(), 0, 0, 0, 220,
                             nomeW);
    txt_desenhar_alpha(sombra, px + (d - sombra.w) * 0.5f + 2.0f,
                       y + d + PS_NOME_GAP + 3.0f - NV_FOCO_LIFT * f * 0.5f, a * 0.90f);
    txt_desenhar_alpha(nome, px + (d - nome.w) * 0.5f,
                       y + d + PS_NOME_GAP - NV_FOCO_LIFT * f * 0.5f, a);
    if (!preparando && pinDe < 0)
      ponteiro_alvo(av.x, av.y, av.w, av.h + PS_NOME_GAP + (float)nome.h,
                    perfilFocar, perfilAtivarAdd, j, 0);
  }
#endif

  // SEM ILHA DE DICAS NO RODAPE (dono, 05/10). So o "Preparando o perfil…"
  // continua, porque e estado e nao instrucao.
  if (preparando) {
    TxtLinha l = txt_linha(TXT_ILHA_APOIO, i18n("Preparando o perfil…"), 209, 207, 204, 255);
    float ilhaW = (float)l.w + PS_ILHA_PAD * 2.0f;
    GfxRect ilha = { (NV_TELA_W - ilhaW) * 0.5f, PS_DICA_Y, ilhaW, PS_ILHA_H };
    plrui_material(ilha, PS_ILHA_H * 0.5f, 0, a);
    txt_desenhar_alpha(l, ilha.x + PS_ILHA_PAD, ilha.y + (ilha.h - (float)l.h) * 0.5f, a);
  }

#ifdef NV_TPK_NUVIO_HOME
  // CLONE-01 (photos 01/02): persistent hold hint at the bottom of the screen.
  { TxtLinha dica = txt_linha(TXT_CAPTION, clone01Dica(), 220, 226, 240, 255);
    txt_desenhar_alpha(dica, (NV_TELA_W - dica.w) * 0.5f, PS_DICA_Y, a); }
#endif
#ifdef NV_TPK_NUVIO_HOME
  if (cloneEditorAberto) {
    cloneEditorDesenha(agora, a);
    if (teclado_aberto()) teclado_desenhar(agora);
  }
  if (cloneCopiaAberto) cloneCopiaDesenha(a);
  else if (cloneAvisoAberto) cloneAvisoDesenha(a);
  else if (cloneApagarAberto) cloneApagarDesenha(a);
  else if (cloneOpcoesAberto) cloneOpcoesDesenha(a);
  else if (!cloneEditorAberto && animPin > 0.004f) desenhaPin();
  // .profile-pin-toast: screen-level action toast (mounted at
  // profileSelectionScreenMethods-01-mount.js:259), fixed bottom-center above
  // everything; the frame clock cleared pinAvisoOk at its 2600ms deadline.
  if (pinAvisoOk[0]) {
    TxtLinha t = txt_linha(TXT_CAPTION, pinAvisoOk, 255, 255, 255, 255);
    GfxRect pill = { (NV_TELA_W - ((float)t.w + 2.0f * CLONE01_PIN_TOAST_PAD_X)) * 0.5f,
                     NV_TELA_H - CLONE01_PIN_TOAST_BOTTOM - (float)t.h
                       - 2.0f * CLONE01_PIN_TOAST_PAD_Y,
                     (float)t.w + 2.0f * CLONE01_PIN_TOAST_PAD_X,
                     (float)t.h + 2.0f * CLONE01_PIN_TOAST_PAD_Y };
    gfx_cor(pill, 0.5f, 0.0f, 0.0f, 0.0f, 0.78f * a);
    gfx_anel_fora(pill, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.14f * a);
    txt_desenhar_alpha(t, pill.x + CLONE01_PIN_TOAST_PAD_X,
                       pill.y + (pill.h - (float)t.h) * 0.5f, a);
  }
#else
  if (animPin > 0.004f) desenhaPin();
#endif
}

#ifdef NV_PERFILSEL_TEST
void perfilsel_teste_estado(PerfilSelTesteEstado *e) {
  int i;
  if (!e) return;
  memset(e, 0, sizeof *e);
  for (i = 0; i < 8; i++) e->foco[i] = animFoco[i];
  e->pin = animPin;
  memcpy(e->luz, muralLuz, sizeof e->luz);
  memcpy(e->luz_alvo, muralLuzAlvo, sizeof e->luz_alvo);
  memcpy(e->fade, muralFade, sizeof e->fade);
  e->mural_tempo = muralTempo;
  e->burst_tempo = muralBurstTempo;
  e->mural_n = muralN;
  e->particulas = muralPartN;
  e->burst = muralBurstN;
#ifdef NV_PERFILSEL_TEST
  e->burst_desenhado = muralBurstDesenhado;
#endif
  for (i = 0; i < 8; i++) e->cont_tem[i] = contCard[i].tem;
  e->amb_t = ambT; e->amb_atual = ambAtual; e->amb_ant = ambAnt;
  e->amb_fonte = !ambTemUrl(ambAtual) ? 0 : ambEhAvatar(ambAtual) ? 2 : 1;
}
#endif

int perfilsel_concluido(void) { return concluido; }
