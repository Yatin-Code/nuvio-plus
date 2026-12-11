// CLONE-01 — focused checks for the official profile chooser copy and the
// sidebar treatment. Includes perfilsel.c so the pure helpers are exercised;
// no GL window and no network. Compiled with and without NV_TPK_NUVIO_HOME.
#include "../src/perfilsel.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NV_TPK_NUVIO_HOME
// The harness builds src/perfis.c without NV_TPK_NUVIO_HOME (tests/
// clone01_nuvio.sh flags only this file), so the guarded Set PIN RPC has no
// object there and flag=on would not link. This stand-in keeps the call to
// the real perfis.c contract while letting each case pick the server's
// answer — which is boolean (perfis.c:598-611: 1 accepted, 0 any failure);
// no case can inject a negative. On the TV the real definition provides the
// symbol and the lock flip on success alone.
static int clone01DefinirResposta = 1;
static char clone01DefinirAtual[16];      // the p_current_pin the API saw
static int clone01DefinirSemAtual;        // 1 = the API got no current PIN
int perfis_definir_pin(int indice, const char *pin, const char *pin_atual) {
  (void)indice; (void)pin;
  clone01DefinirSemAtual = pin_atual == NULL;
  snprintf(clone01DefinirAtual, sizeof clone01DefinirAtual, "%s", pin_atual ? pin_atual : "");
  return clone01DefinirResposta;
}
// Same stand-in shape for the Remove PIN RPC (boolean: 1 cleared, 0 any
// failure — perfis.c:606-611); the typed current PIN is the whole request.
static int clone01RemoverResposta = 1;
static char clone01RemoverValor[16];      // the current PIN the API saw
int perfis_remover_pin(int indice, const char *pin_atual) {
  (void)indice;
  snprintf(clone01RemoverValor, sizeof clone01RemoverValor, "%s", pin_atual ? pin_atual : "");
  return clone01RemoverResposta;
}
// The create route's persistence stands in the same way (the guarded
// perfis_criar has no object in the flag-off src build). Boolean like the
// real one — 1 created, 0 any failure; the typed name is recorded so a case
// can check what the overlay sent.
static int clone01CriarResposta = 1;
static char clone01CriarNome[64];
int perfis_criar(const char *nome, uint64_t geracao) {
  (void)geracao;
  snprintf(clone01CriarNome, sizeof clone01CriarNome, "%s", nome ? nome : "");
  return clone01CriarResposta;
}
int perfis_renomear(const char *nome, int indice, uint64_t geracao) {
  (void)indice;
  return perfis_criar(nome, geracao);
}
// Same stand-in shape for Delete (boolean: 1 deleted, 0 any failure) and
// Copy Settings (boolean: 1 copied, 0 any failure) — perfis.c's contracts.
static int clone01ApagarResposta = 1;
static int clone01ApagarIndiceVisto;
int perfis_apagar(int indice, uint64_t geracao) {
  (void)geracao;
  clone01ApagarIndiceVisto = indice;
  return clone01ApagarResposta;
}
static int clone01CopiarResposta = 1;
static int clone01CopiarOrigem, clone01CopiarDestino, clone01CopiarCred;
int perfis_copiar_ajustes(int origem, int destino, int copiarCredenciais,
                          uint64_t geracao) {
  (void)geracao;
  clone01CopiarOrigem = origem;
  clone01CopiarDestino = destino;
  clone01CopiarCred = copiarCredenciais;
  return clone01CopiarResposta;
}
#endif

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  // Official TV photos 01/02: title, subtitle, PRIMARY badge, hold hint.
  assert(clone01Titulo() && clone01Titulo()[0]);
  assert(!strcmp(clone01Subtitulo(), "Select a profile to continue"));
  assert(!strcmp(clone01Primario(), "PRIMARY"));
  assert(!strcmp(clone01Dica(), "Hold to manage profile"));
  // Generic fixtures only: no real profile names from the photos.
  assert(strstr(clone01Subtitulo(), "Yatin") == NULL);
  assert(strstr(clone01Dica(), "mummy") == NULL);
  // profileSelectionScreen.js PROFILE_PIN_TEXT: unlock copy and status states.
  assert(!strcmp(clone01PinTitulo("Yatin"), "Enter your PIN to access Yatin."));
  assert(!strcmp(clone01PinSuporte(), "Use your remote or keyboard to enter 4 digits."));
  assert(!strcmp(clone01PinVerificando(), "Verifying…"));
  assert(!strcmp(clone01PinErro(), "Invalid PIN. Try again."));
  assert(!strcmp(clone01PinFalha(), "Could not verify PIN. Try again."));
  assert(!strcmp(clone01PinEsqueci(), "Forgot PIN? Reset it from your Nuvio account page."));
  assert(!strcmp(clone01PinVoltar(), "Press back to cancel"));
  { float r, g, b;
    clone01PinDotCor(0, &r, &g, &b); assert(r == 1.0f && g == 1.0f && b == 1.0f);
    clone01PinDotCor(1, &r, &g, &b); assert(r == 0.89f && g == 0.36f && b == 0.36f); }
  assert(CLONE01_PIN_CURSOR_W == 4.0f && CLONE01_PIN_CURSOR_H == 80.0f);
  assert(clone01PinCursorVisivel(0, 0, 0));
  assert(!clone01PinCursorVisivel(4, 0, 0));
  assert(!clone01PinCursorVisivel(0, 1, 0));
  assert(!clone01PinCursorVisivel(0, 0, 1));
  assert(clone01PinCursorX(100.0f, 2) == 189.0f);
  // components-04.css .profile-pin-box-row/.profile-pin-box: four 236px
  // boxes, 28px gaps, 4px radius, 2px idle/4px active or error border.
  assert(CLONE01_PIN_BOX_N == 4);
  assert(CLONE01_PIN_BOX_W == 236.0f && CLONE01_PIN_BOX_H == 236.0f);
  assert(CLONE01_PIN_BOX_GAP == 28.0f);
  assert(CLONE01_PIN_BOX_RADIUS == 4.0f / 236.0f);
  assert(clone01PinBoxRowW() == 1028.0f);
  assert(clone01PinBoxX(0.0f) == (NV_TELA_W - 1028.0f) * 0.5f);
  assert(clone01PinBoxAtiva(0, 0, 0, 0));
  assert(!clone01PinBoxAtiva(0, 4, 0, 0));
  assert(!clone01PinBoxAtiva(0, 0, 1, 0));
  assert(clone01PinBoxBorda(0, 0, 0, 0) == 4.0f);
  assert(clone01PinBoxBorda(0, 4, 0, 0) == 2.0f);
  assert(clone01PinBoxBorda(0, 0, 1, 0) == 4.0f);
  // components-03.css .profile-badge { margin-top: 16px }: the yellow PRIMARY
  // label clears the name by 16 px, not by the old PS_SELO_GAP * 0.5f (6 px).
  assert(clone01SeloGap() == 16.0f);
  assert(clone01SeloY(100.0f, 30.0f) == 146.0f);
  assert(clone01SeloY(100.0f, 30.0f) - (100.0f + 30.0f) == 16.0f);
  assert(clone01SeloGap() != PS_SELO_GAP * 0.5f);
  // components-04.css .profile-pin-keypad is a 3-column grid filled in DOM
  // order 1-9, delete, 0; .profile-pin-key:last-child { grid-column: 2 }
  // pins 0 to the middle, so the bottom row is delete, 0, empty. Clone builds
  // must use that row, and the D-pad must follow it.
  assert(PS_PIN_APAGAR == 9);
  assert(PS_PIN_ZERO == 10);
  assert(PS_PIN_VAZIO == 11);
  pinFoco = 6; eventoPin(SDLK_DOWN); assert(pinFoco == PS_PIN_APAGAR);  // 7 -> delete
  pinFoco = 7; eventoPin(SDLK_DOWN); assert(pinFoco == PS_PIN_ZERO);    // 8 -> 0
  pinFoco = 8; eventoPin(SDLK_DOWN); assert(pinFoco == PS_PIN_ZERO);    // 9 -> blank cell, remapped to 0
  pinFoco = PS_PIN_ZERO; eventoPin(SDLK_RIGHT); assert(pinFoco == PS_PIN_ZERO);  // empty cell, no move
  pinFoco = PS_PIN_ZERO; eventoPin(SDLK_LEFT); assert(pinFoco == PS_PIN_APAGAR);
  pinFoco = PS_PIN_APAGAR; eventoPin(SDLK_RIGHT); assert(pinFoco == PS_PIN_ZERO);
  strcpy(pin, "12"); pinFoco = PS_PIN_APAGAR; eventoPin(SDLK_RETURN);
  assert(!strcmp(pin, "1"));
  pin[0] = 0;
  // components-04.css .profile-pin-key: min(5.21vw,100px) x min(3.65vw,70px),
  // gap min(.73vw,14px), radius min(.63vw,12px), font 36px. gfx_cor takes the
  // corner radius as a fraction of the rect height, so 12px on a 70px key is
  // 12/70. Pad: 3*100+2*14 = 328 wide, 4*70+3*14 = 322 tall.
  assert(PS_TECLA == 100.0f);
  assert(PS_TECLA_ALT == 70.0f);
  assert(PS_TECLA_GAP == 14.0f);
  assert(PS_TECLA_TXT == TXT_HEADLINE);
  assert(PS_TECLA_RAIO == 12.0f / 70.0f);
  assert(PS_TECLA_COLS * PS_TECLA + (PS_TECLA_COLS - 1) * PS_TECLA_GAP == 328.0f);
  assert(PS_TECLA_LINS * PS_TECLA_ALT + (PS_TECLA_LINS - 1) * PS_TECLA_GAP == 322.0f);
  // CLONE-02 editor shell: components-04.css caps the 92vw panel at 1960px,
  // uses 64px padding/40px radius, a 560px preview column and a 210px avatar.
  assert(fabsf(clone01EditorPanelW(1920.0f) - 1766.4f) < 0.01f);
  assert(fabsf(clone01EditorPad(1920.0f) - 63.936f) < 0.01f);
  assert(fabsf(clone01EditorRadius(1920.0f) - 39.936f) < 0.01f);
  assert(clone01EditorPreviewW(1920.0f) == 560.0f);
  assert(clone01EditorAvatar(1920.0f) == 210.0f);
  assert(clone01EditorBodyH(1920.0f) == 720.0f);
  { // Focus map against -04 moveEditorFocus.  Grid columns follow the
    // official panes: avatars 4 columns, backgrounds 3 (components-05.css).
    // Content moves prefer the is-selected node, else the first
    // (-03 getPreferredEditorContentButton / -04 getPreferredEditorAvatarButton).
    Clone01EditorLayout nav = { 0, 1, 0, 3, 6, 0, 4, 3, 1, -1 };
    Clone01EditorLayout fundo = { 0, 1, 1, 3, 6, 6, 4, 3, 1, 1 };
    Clone01EditorLayout morto = { 0, 0, 0, 1, 0, 0, 4, 3, 0, -1 };
    Clone01EditorFocus a, b;
    a = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
    assert(clone01EditorMove(nav, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0)));
    assert(clone01EditorMove(nav, a, SDLK_RIGHT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0)));
    assert(clone01EditorMove(nav, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
    a = clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0);
    assert(clone01EditorMove(nav, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
    assert(clone01EditorMove(nav, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0)));
    assert(clone01EditorMove(nav, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 0)));
    a = clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0);
    assert(clone01EditorMove(nav, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0)));
    assert(clone01EditorMove(nav, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
    assert(clone01EditorMove(nav, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 0)));
    { Clone01EditorLayout sel = nav; sel.selectedContent = 3;
      a = clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0);
      assert(clone01EditorMove(sel, a, SDLK_DOWN, &b));
      assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 3)));
      a = clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0);
      assert(clone01EditorMove(sel, a, SDLK_DOWN, &b));
      assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 3))); }
    // Avatar grid is 4 columns; up past row 0 rises to the category row
    // first (-04 avatar up: preferredCategoryButton before preferredTab).
    a = clone01EditorFocus(CLONE01_EDITOR_AVATAR, 1);
    assert(clone01EditorMove(nav, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 0)));
    assert(clone01EditorMove(nav, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 5)));
    assert(clone01EditorMove(nav, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0)));
    a = clone01EditorFocus(CLONE01_EDITOR_AVATAR, 3);
    assert(!clone01EditorMove(nav, a, SDLK_RIGHT, &b));
    a = clone01EditorFocus(CLONE01_EDITOR_AVATAR, 5);
    assert(clone01EditorMove(nav, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_AVATAR, 1)));
    // Background pane: 3 columns; up past row 0 rises to the tab row first.
    a = clone01EditorFocus(CLONE01_EDITOR_TAB_BACKGROUND, 0);
    assert(clone01EditorMove(fundo, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_TAB_AVATAR, 0)));
    assert(clone01EditorMove(fundo, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_BACKGROUND, 1)));
    a = clone01EditorFocus(CLONE01_EDITOR_BACKGROUND, 2);
    assert(clone01EditorMove(fundo, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_BACKGROUND, 5)));
    assert(clone01EditorMove(fundo, a, SDLK_UP, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_TAB_BACKGROUND, 0)));
    a = clone01EditorFocus(CLONE01_EDITOR_BACKGROUND, 0);
    assert(clone01EditorMove(fundo, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
    // The real shell: one "all" chip, no catalog tiles, no background tab and
    // submit pinned disabled (no persist RPC) — the D-pad never lands on the
    // disabled submit and empty panes hold focus in place.
    a = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
    assert(!clone01EditorMove(morto, a, SDLK_UP, &b));
    assert(clone01EditorMove(morto, a, SDLK_RIGHT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0)));
    assert(clone01EditorMove(morto, a, SDLK_DOWN, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
    a = clone01EditorFocus(CLONE01_EDITOR_CATEGORY, 0);
    assert(!clone01EditorMove(morto, a, SDLK_DOWN, &b));
    assert(clone01EditorMove(morto, a, SDLK_LEFT, &b));
    assert(clone01EditorSameFocus(b, clone01EditorFocus(CLONE01_EDITOR_CANCEL, 0)));
  }
  { // Corrected shell geometry, all derived from the official CSS (values in
    // px at the 1920 viewport).  components-04.css .profile-editor-preview:
    // 104px top / 48px side padding -> inner width 560-96 = 464.
    assert(CLONE01_EDITOR_PREVIEW_PAD_TOP == 104.0f);
    assert(CLONE01_EDITOR_PREVIEW_PAD_X == 48.0f);
    assert(CLONE01_EDITOR_PREVIEW_GAP == 36.0f);
    assert(clone01EditorPreviewInnerW(1920.0f) == 464.0f);
    assert(clone01EditorBodyX(1920.0f) == (1920.0f - clone01EditorPanelW(1920.0f)) * 0.5f
                                             + clone01EditorPad(1920.0f));
    // components-05.css .profile-editor-divider: 2px wide, 640px tall, 68px
    // below the body top, 36px after the preview column and before the pane.
    assert(CLONE01_EDITOR_DIVIDER_W == 2.0f);
    assert(CLONE01_EDITOR_DIVIDER_H == 640.0f);
    assert(CLONE01_EDITOR_DIVIDER_TOP == 68.0f);
    assert(CLONE01_EDITOR_DIVIDER_GAP == 36.0f);
    assert(clone01EditorDividerX(1920.0f)
           == clone01EditorBodyX(1920.0f) + clone01EditorPreviewW(1920.0f) + 36.0f);
    assert(clone01EditorPickerX(1920.0f)
           == clone01EditorDividerX(1920.0f) + 2.0f + 36.0f);
    assert(clone01EditorPickerW(1920.0f)
           == (1920.0f + clone01EditorPanelW(1920.0f)) * 0.5f
              - clone01EditorPad(1920.0f) - clone01EditorPickerX(1920.0f));
    // The old field shell overflowed the preview (512px inside a 560px
    // column); the corrected one is the full 464px inner width with the
    // components-05.css field metrics (28px padding, 26px radius, 2px
    // border) and the cancel button 24px vertical padding, radius 24.
    assert(CLONE01_EDITOR_FIELD_PAD == 28.0f);
    assert(CLONE01_EDITOR_FIELD_RADIUS == 26.0f);
    assert(CLONE01_EDITOR_FIELD_BORDER == 2.0f);
    assert(CLONE01_EDITOR_BTN_PAD_V == 24.0f);
    assert(CLONE01_EDITOR_BTN_RADIUS == 24.0f);
    // components-05.css:30-39 input and :329-339 button text: 30px at
    // line-height 1.2 -> a 36px line box.  Border-box heights: field
    // 36 + 2*28 + 2*2 = 96, button 36 + 2*24 + 2*1 = 86.
    assert(CLONE01_EDITOR_INPUT_LINE == 36.0f);
    assert(CLONE01_EDITOR_BTN_BORDER == 1.0f);
    assert(clone01EditorFieldH() == 96.0f);
    assert(clone01EditorBotaoH() == 86.0f);
    // components-05.css: 24px pane gaps, 16px row gap with 8px bottom pad,
    // 188px full-stretch empty card (radius 20) and 8px hint margin.
    assert(CLONE01_EDITOR_PANE_GAP == 24.0f);
    assert(CLONE01_EDITOR_ROW_GAP == 16.0f);
    assert(CLONE01_EDITOR_ROW_PAD_B == 8.0f);
    assert(CLONE01_EDITOR_EMPTY_H == 188.0f);
    assert(CLONE01_EDITOR_EMPTY_RADIUS == 20.0f);
    assert(CLONE01_EDITOR_HINT_GAP == 8.0f);
    // -02 renderEditorOverlay: the chip's is-selected follows the pinned
    // "all" category, not focus, so it stays selected even while the name
    // field holds focus (openEditEditor pins category to "all", index 0).
    assert(clone01EditorCategoriaSelecionada(CLONE01_EDITOR_NAME, 0, 0) == 1);
    assert(clone01EditorCategoriaSelecionada(CLONE01_EDITOR_CATEGORY, 0, 0) == 1);
    assert(clone01EditorCategoriaSelecionada(CLONE01_EDITOR_CATEGORY, 0, 1) == 0);
  }
  { // 10.10 Profile Options hold entry.  Official hold delay is 650ms
    // (PROFILE_HOLD_DELAY_MS, profileSelectionScreen.js:84); the finger
    // threshold actually in force is the shared pointer clock NV_HOLD_MS.
    assert(NV_HOLD_MS == 700);
    // components-05.css:400-460 NuvioDialog shell: the options dialog panel
    // is 37.5vw wide (360dp at the 960dp reference screen -> 720px at 1920),
    // inside a 0.84-black backdrop with 48px side padding; the panel carries
    // 48px padding, a 32px column gap and a 32px radius.
    assert(CLONE01_OPCOES_W_VW == 37.5f);
    assert(clone01OpcoesPainelW(1920.0f) == 720.0f);
    assert(CLONE01_OPCOES_BG == 0.84f);
    assert(CLONE01_OPCOES_PAD == 48.0f);
    assert(CLONE01_OPCOES_GAP == 32.0f);
    assert(CLONE01_OPCOES_RAIO == 32.0f);
    // components-06.css .nuvio-dialog-button: full-width pill, 20px/32px
    // padding, min-height 80px — the min wins for a 28px TXT_CALLOUT line.
    assert(CLONE01_OPCOES_BOTAO_MIN == 80.0f);
    assert(CLONE01_OPCOES_BOTAO_PAD_V == 20.0f);
    assert(CLONE01_OPCOES_BOTAO_PAD_X == 32.0f);
    assert(clone01OpcoesBotaoH(34.0f) == 80.0f);
    assert(clone01OpcoesBotaoH(45.0f) == 85.0f);
    // closeOptionsDialog restores focus by profile id, not by slot (official
    // pendingFocusKey "profile:<id>"): a reordered list must still land on the
    // same person, and a vanished profile falls back to the first card.
    { int ids[5] = { 4, 7, 9, 11, 13 };
      assert(clone01OpcoesSlotDoIndice(ids, 5, 4) == 0);
      assert(clone01OpcoesSlotDoIndice(ids, 5, 9) == 2);
      assert(clone01OpcoesSlotDoIndice(ids, 5, 13) == 4);
      assert(clone01OpcoesSlotDoIndice(ids, 5, 99) == -1);   // vanished
      assert(clone01OpcoesSlotDoIndice(ids, 5, 0) == -1);    // no id
      assert(clone01OpcoesSlotDoIndice(NULL, 0, 9) == -1); }
    assert(clone01OpcoesRestaurarFoco(9, 0) == -1);   // empty chooser
    // components-06.css focused button: scale(1.1) on a ~300ms spring, with
    // 150ms panel enter (components-06.css .nuvio-dialog-panel-enter).
    assert(CLONE01_OPCOES_ESCALA_FOCO == 1.1f);
    assert(CLONE01_OPCOES_ENTRADA_MS == 150.0f);
    assert(CLONE01_OPCOES_FOCO_MS == 300.0f);
    // .nuvio-dialog-title is 40px Medium; the guarded TXT_LOGIN_CARD is the
    // one native style declared as 40 / 500.  The weight itself cannot be
    // read through txt_estilo_medidas here: this harness compiles src/*.c
    // flag-off and only the test unit flag-on, so the flag-only tail of the
    // ESTILOS table is absent and the lookup would clamp to style 0.
    assert(CLONE01_OPCOES_TITULO == TXT_LOGIN_CARD);
  }
  { // 10.11 remote long-Enter (Methods-05:213-261).  The keyboard hold uses
    // the official PROFILE_HOLD_DELAY_MS of 650ms
    // (profileSelectionScreen.js:84); the pointer/touch hold keeps the
    // shared NV_HOLD_MS of 700ms (documented delta, unchanged).
    assert(CLONE01_HOLD_MS == 650);
    assert(NV_HOLD_MS == 700);
    // Slow-frame-safe per-frame verdict (the segurar.h #387 property at the
    // official 650ms): measured from the last event read, not the call
    // instant; the signed compare survives the Uint32 wraparound.
    assert(clone01SeguroVenceu(0, 1) == 0);
    assert(clone01SeguroVenceu(650, 1) == 0);
    assert(clone01SeguroVenceu(651, 1) == 1);
    assert(clone01SeguroVenceu(50, (Uint32)-100) == 0);   // 150ms held
    assert(clone01SeguroVenceu(650, (Uint32)-100) == 1);  // 750ms held
    // completePendingProfileHold decide-at-release: the per-frame verdict
    // alone opens the dialog; a short raw duration does not; the official
    // 650 boundary goes long.
    assert(clone01SoltarVeredito(0, 0) == 0);
    assert(clone01SoltarVeredito(0, 649) == 0);
    assert(clone01SoltarVeredito(0, 650) == 1);
    assert(clone01SoltarVeredito(1, 0) == 1);
    // Remote release routing: a long hold on the SAME card is consumed by the
    // Options dialog and must never fall through to escolher(); a short
    // release selects the focused card; a long hold whose card lost focus is
    // still the ordinary selection; blocked states do nothing.
    assert(clone01SoltarDecisao(0, 1, 2, 2, 4) == PS_SOLTAR_OPCOES);
    assert(clone01SoltarDecisao(0, 1, 2, 2, 4) != PS_SOLTAR_ESCOLHER);
    assert(clone01SoltarDecisao(0, 0, 2, 2, 4) == PS_SOLTAR_ESCOLHER);
    assert(clone01SoltarDecisao(0, 1, 2, 3, 4) == PS_SOLTAR_ESCOLHER);
    assert(clone01SoltarDecisao(1, 1, 2, 2, 4) == PS_SOLTAR_NADA);
    assert(clone01SoltarDecisao(0, 1, 2, -1, 0) == PS_SOLTAR_NADA);
    // The held key's KEYUP is consumed either way: with no profiles on the
    // host the guards reject, but the clock is disarmed — one decision per
    // press.
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYUP;
      ev.key.keysym.sym = SDLK_RETURN;
      psOkDesde = 1000; psOkSlot = 0; psOkTentou = 0; psLeitura = 0;
      psOpcoesSuprimir = 0;
      assert(psSoltarOk(&ev) == 0);
      assert(psOkDesde == 0 && psOkSlot == -1);
    }
    // Methods-07:255 keydown arming: the first arm starts the clock; a
    // repeat=0 KEYDOWN for the same focused card preserves it (some TV
    // firmware repeats a held key as separate repeat=0 events — restarting
    // would keep a real hold from crossing 650ms); a real SDL repeat never
    // touches it; a newly focused card re-arms and replaces the target.
    psOkDesde = 0; psOkSlot = -1; psOkTentou = 1;
    psArmarOk(0, 2, 5000);   // first arm
    assert(psOkDesde == 5000 && psOkSlot == 2 && psOkTentou == 0);
    psOkTentou = 1;          // pretend the timer already fired
    psArmarOk(0, 2, 6200);   // same card, firmware repeat=0: preserved
    assert(psOkDesde == 5000 && psOkSlot == 2 && psOkTentou == 1);
    psArmarOk(1, 2, 6300);   // a real SDL repeat: preserved too
    assert(psOkDesde == 5000 && psOkSlot == 2);
    psArmarOk(0, 3, 6400);   // focus moved: re-arm, pending target replaced
    assert(psOkDesde == 6400 && psOkSlot == 3 && psOkTentou == 0);
    psOkDesde = 0; psOkSlot = -1;
    // Official NuvioDialog _enterSuppressed (nuvioDialog.js:78-85,331,349):
    // every successful cloneOpcoesAbrir arms the latch (Methods-05:181-182
    // always passes suppressEnterUntilKeyUp: true), including a release-open
    // whose triggering keyup was already dispatched — so the FIRST post-open
    // Enter is blocked through its KEYUP, and a subsequent fresh Enter
    // activates Edit.  The host sets the state a successful open produces
    // (no profile fixture to drive cloneOpcoesAbrir itself); the block/clear
    // accept transitions below are the real code paths.
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.key.keysym.sym = SDLK_RETURN;
      cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 0;
      psOpcoesSuprimir = 1;      // armed by the open (nuvioDialog.js:85)
      ev.type = SDL_KEYDOWN; ev.key.repeat = 0;
      cloneOpcoesEvento(&ev);
      assert(cloneOpcoesAberto == 1);    // first post-open Enter: blocked
      ev.key.repeat = 1;
      cloneOpcoesEvento(&ev);
      assert(cloneOpcoesAberto == 1);    // a platform repeat: blocked too
      ev.type = SDL_KEYUP; ev.key.repeat = 0;
      perfilsel_evento(&ev);
      assert(psOpcoesSuprimir == 0);     // that press's KEYUP clears
      ev.type = SDL_KEYDOWN;
      cloneOpcoesEvento(&ev);            // subsequent fresh Enter: accepted
      assert(cloneOpcoesAberto == 0 && cloneOpcoesSlot == -1);
      psOpcoesSuprimir = 0;
    }
    // Enter/focus ramps: the panel fades/scales in from the open state, the
    // focused row grows toward the 1.1 button scale, and closing clears both.
    cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 0;
    cloneOpcoesIndice = 0;
    cloneOpcoesAbertura = 0.0f;
    memset(cloneOpcoesFocoAnim, 0, sizeof cloneOpcoesFocoAnim);
    perfilsel_atualizar(1.0f / 60.0f, 10000);
    assert(cloneOpcoesAbertura > 0.0f && cloneOpcoesAbertura <= 1.0f);
    assert(cloneOpcoesFocoAnim[0] > 0.0f);
    assert(cloneOpcoesFocoAnim[1] == 0.0f);
    cloneOpcoesFoco = 1;   // moving focus shrinks row 0 and grows row 1
    { int q;
      for (q = 0; q < 30; q++)
        perfilsel_atualizar(1.0f / 60.0f, 10016u + (Uint32)q * 16u); }
    assert(cloneOpcoesFocoAnim[1] > cloneOpcoesFocoAnim[0]);
    cloneOpcoesFechar();
    assert(cloneOpcoesAberto == 0 && cloneOpcoesSlot == -1 && cloneOpcoesIndice == 0);
    assert(cloneOpcoesAbertura == 0.0f);
    assert(cloneOpcoesFocoAnim[0] == 0.0f && cloneOpcoesFocoAnim[1] == 0.0f);
  }
  { // 10.12 Set PIN from Profile Options (Methods-05:113-131,273-306;
    // Methods-06:20-49,117-143).  Copy is the official PROFILE_PIN_TEXT.
    assert(!strcmp(clone01PinBotaoSet(), "Set PIN"));
    assert(!strcmp(clone01PinTituloCriar("Yatin"), "Create a 4-digit PIN for Yatin."));
    assert(!strcmp(clone01PinTituloCriar(""), "Create a 4-digit PIN for profile."));
    assert(!strcmp(clone01PinTituloConfirmar(), "Confirm your new PIN."));
    assert(!strcmp(clone01PinSuporteCriar(), "This PIN will be required before opening this profile."));
    assert(!strcmp(clone01PinSuporteConfirmar(), "Re-enter the same 4 digits to finish setup."));
    assert(!strcmp(clone01PinGravando(), "Saving…"));
    assert(!strcmp(clone01PinDivergente(), "PINs did not match. Enter a new PIN again."));
    assert(!strcmp(clone01PinFalhaGravar(), "Could not save PIN. Try again."));
    // PROFILE_PIN_TEXT.saved (profileSelectionScreen.js:107) — the toast the
    // accepted set route raises (Methods-06:36).
    assert(!strcmp(clone01PinSalvo("Yatin"), "PIN saved for Yatin."));
    assert(!strcmp(clone01PinSalvo(""), "PIN saved for profile."));
    // .profile-pin-toast (components-04.css:160-174): fixed 34px from the
    // bottom, 14px/24px padding; setPinActionMessage expires it at 2600ms.
    assert(CLONE01_PIN_TOAST_BOTTOM == 34.0f);
    assert(CLONE01_PIN_TOAST_PAD_X == 24.0f && CLONE01_PIN_TOAST_PAD_Y == 14.0f);
    assert(CLONE01_PIN_TOAST_MS == 2600);
    // The support line picks its copy by state: Verifying during the unlock
    // check is the first branch, then Saving, then the error slots, then the
    // per-stage support text (Methods-06 error slots + 10.12 set copy).
    { int v0 = verificando, g0 = pinGravando, e0 = pinErrado, r0 = pinRede, s0 = pinSetEtapa;
      verificando = 0; pinGravando = 0; pinErrado = 0; pinRede = 0; pinSetEtapa = 0;
      assert(!strcmp(clone01PinSuporteLinha(), "Use your remote or keyboard to enter 4 digits."));
      verificando = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Verifying…"));
      verificando = 0; pinGravando = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Saving…"));
      pinGravando = 0; pinRede = 1; pinSetEtapa = 2;
      assert(!strcmp(clone01PinSuporteLinha(), "Could not save PIN. Try again."));
      pinSetEtapa = 0;
      assert(!strcmp(clone01PinSuporteLinha(), "Could not verify PIN. Try again."));
      pinRede = 0; pinErrado = 1; pinSetEtapa = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "PINs did not match. Enter a new PIN again."));
      pinSetEtapa = 2;
      assert(!strcmp(clone01PinSuporteLinha(), "Could not save PIN. Try again."));
      pinSetEtapa = 0;
      assert(!strcmp(clone01PinSuporteLinha(), "Invalid PIN. Try again."));
      pinSetEtapa = 2;
      pinErrado = 0;
      assert(!strcmp(clone01PinSuporteLinha(), "Re-enter the same 4 digits to finish setup."));
      pinSetEtapa = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "This PIN will be required before opening this profile."));
      verificando = v0; pinGravando = g0; pinErrado = e0; pinRede = r0; pinSetEtapa = s0;
    }
    // Official NuvioDialog arrow navigation clamps at the stack ends; a
    // single-row stack (locked profile: no Set action) never moves.
    assert(clone01OpcoesFocoMover(0, 2, 1) == 1);
    assert(clone01OpcoesFocoMover(1, 2, 1) == 1);
    assert(clone01OpcoesFocoMover(1, 2, -1) == 0);
    assert(clone01OpcoesFocoMover(0, 2, -1) == 0);
    assert(clone01OpcoesFocoMover(0, 1, 1) == 0);
    assert(clone01OpcoesFocoMover(0, 1, -1) == 0);
    // NuvioDialog routes Right with Down and Left with Up
    // (nuvioDialog.js:296-325). With no profiles every dialog is single-row,
    // so the event route lands clamped on the only row; the two-row end
    // clamps are the helper asserts above.
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYDOWN; ev.key.repeat = 0;
      cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 0;
      psOpcoesSuprimir = 0;
      ev.key.keysym.sym = SDLK_RIGHT;
      cloneOpcoesEvento(&ev);
      assert(cloneOpcoesFoco == 0);
      ev.key.keysym.sym = SDLK_LEFT;
      cloneOpcoesEvento(&ev);
      assert(cloneOpcoesFoco == 0);
      cloneOpcoesAberto = 0; cloneOpcoesSlot = -1;
    }
    // The Set action exists only for an unlocked profile (PERFIL_ACAO_ENTRAR);
    // with no profiles on the host every slot is NADA.
    assert(cloneOpcoesTemPin(0) == 0);
    // Activation rechecks that eligibility (the draw's row gate can go stale
    // before Enter or a tap lands): a now-locked or vanished profile keeps
    // the dialog open and the set flow never arms.
    cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 0;
    pinDe = -1; pinSetEtapa = 0; pin[0] = 0; pinRascunho[0] = 0;
    cloneOpcoesDefinir();
    assert(cloneOpcoesAberto == 1 && cloneOpcoesSlot == 0);
    assert(pinDe == -1 && pinSetEtapa == 0 && pin[0] == 0 && pinRascunho[0] == 0);
    cloneOpcoesAberto = 0; cloneOpcoesSlot = -1;
    // The set flow on the shared overlay: create stashes the draft and moves
    // to confirm; a mismatch restarts create with the error state; a match
    // routes to the save RPC (here: no profiles, so the launcher refuses
    // with the network state and never starts a thread).
    pinDe = 0; pinSetEtapa = 1; pinRascunho[0] = 0; pin[0] = 0;
    pinErrado = pinRede = 0; pinGravando = 0; pinTremor = 0.0f;
    strcpy(pin, "1234");
    pinEtapaCompleta();
    assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "1234") && pin[0] == 0);
    strcpy(pin, "9999");
    pinEtapaCompleta();                        // mismatch
    assert(pinSetEtapa == 1 && pin[0] == 0 && pinRascunho[0] == 0);
    assert(pinErrado == 1 && pinRede == 0);
    strcpy(pin, "1234");
    pinEtapaCompleta();                        // re-create after the mismatch
    assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "1234") && pin[0] == 0);
    strcpy(pin, "1234");
    pinEtapaCompleta();                        // match -> save route
    assert(pinRede == 1 && pinGravando == 0);  // no fixture: refused, no thread
    assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "1234") && !strcmp(pin, "1234"));
    // isPinOperationInProgress (Methods-06:172-182): entry and delete are
    // blocked while the save runs; Back is the exception and closes the
    // overlay anyway — closePinOverlay (Methods-05:308-342) resets the stage
    // and draft and hands focus back to the profile card.
    pinGravando = 1;
    { unsigned g = atomic_load(&pinGeracao);   // the in-flight worker's generation
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      eventoPin(SDLK_5);
      assert(strlen(pin) == 4);                // entry blocked
      eventoPin(SDLK_BACKSPACE);
      assert(strlen(pin) == 4);                // delete blocked too
      eventoPin(SDLK_ESCAPE);                  // Back: closes even in flight
      assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0);
      assert(pinRascunho[0] == 0 && pin[0] == 0 && pinErrado == 0 && pinRede == 0);
      fioDefinir(t);                           // the worker lands after Back
      assert(atomic_load(&resultadoPin) == 0);      // live slot untouched
      // Methods-06:20-49 run to the end after the await: the late SUCCESS
      // is kept (the lock already changed in perfis.c), and the next frame
      // shows the saved toast WITHOUT reopening the overlay.
      assert(atomic_load(&resultadoPinAtrasado) == 1);
      assert(pinDe == -1 && pinSetEtapa == 0 && pinGravando == 0);
      perfilsel_atualizar(1.0f / 60.0f, 8000);
      assert(!strcmp(pinAvisoOk, "PIN saved for profile."));
      assert(pinAvisoOkAte == 8000 + CLONE01_PIN_TOAST_MS);
      assert(pinDe == -1 && pinSetEtapa == 0 && pinGravando == 0);
      perfilsel_atualizar(1.0f / 60.0f, 8000 + CLONE01_PIN_TOAST_MS);
      assert(pinAvisoOk[0] == 0);
    }
    // A late FAILURE after Back reopens nothing and toasts nothing.
    pinAvisoOk[0] = 0;
    pinDe = 0; pinSetEtapa = 1; pin[0] = 0; pinGravando = 1;
    { unsigned g = atomic_load(&pinGeracao);
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "1234");
      eventoPin(SDLK_ESCAPE);                  // cancel -> record + close
      clone01DefinirResposta = 0;
      fioDefinir(t);
      assert(atomic_load(&resultadoPin) == 0
             && atomic_load(&resultadoPinAtrasado) == 0);  // failure dropped
      perfilsel_atualizar(1.0f / 60.0f, 8200);
      assert(pinAvisoOk[0] == 0 && pinDe == -1 && pinSetEtapa == 0);
      clone01DefinirResposta = 1;
    }
    // A fresh session ignores the stale reply: with a NEW overlay open, the
    // cancelled worker's late success is discarded — no toast, no reopen.
    pinAvisoOk[0] = 0;
    pinDe = 0; pinSetEtapa = 1; pin[0] = 0; pinGravando = 1;
    { unsigned g = atomic_load(&pinGeracao);
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "1234");
      eventoPin(SDLK_ESCAPE);                  // cancel -> record + close
      assert(pinDe == -1 && atomic_load(&resultadoPinAtrasado) == 0);
      pinDe = 0; pinSetEtapa = 1; pinGravando = 1;   // a new set flow arms
      fioDefinir(t);
      assert(atomic_load(&resultadoPinAtrasado) == 0);  // stale: ignored
      perfilsel_atualizar(1.0f / 60.0f, 8300);
      assert(pinAvisoOk[0] == 0);
      pinGravando = 0; pinDe = -1; pinSetEtapa = 0;
    }
    // But the D-pad still moves the keypad focus while saving
    // (Methods-06:184-189); only entry, delete and activate are blocked
    // (:170-177,191-196), and Back still closes (:179-182).
    pinDe = 0; pinSetEtapa = 1; pin[0] = 0; pinRascunho[0] = 0;
    pinErrado = pinRede = 0; pinGravando = 1;
    pinFoco = PS_PIN_INICIO;
    eventoPin(SDLK_5);
    assert(pin[0] == 0);                              // entry blocked
    eventoPin(SDLK_RIGHT);
    assert(pinFoco == PS_PIN_INICIO + 1);             // focus still moves
    eventoPin(SDLK_LEFT);
    assert(pinFoco == PS_PIN_INICIO);
    eventoPin(SDLK_DOWN);
    assert(pinFoco == PS_PIN_INICIO + PS_TECLA_COLS);
    eventoPin(SDLK_UP);
    assert(pinFoco == PS_PIN_INICIO);
    strcpy(pin, "1");
    eventoPin(SDLK_BACKSPACE);
    assert(!strcmp(pin, "1"));                        // delete blocked
    eventoPin(SDLK_RETURN);
    assert(pinGravando == 1 && !strcmp(pin, "1"));    // activate blocked
    eventoPin(SDLK_ESCAPE);                           // Back still closes
    assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0 && pin[0] == 0);
    pinErrado = pinRede = 0;
    // Save results. The launcher refuses without a profile row (asserted
    // above), so the thread body runs directly here — the same function the
    // pthread would enter — with the stub standing in for the RPC, and the
    // per-frame consumer in perfilsel_atualizar acting on it. The RPC
    // contract is boolean (perfis.c:598-611: 1 accepted, 0 any failure —
    // no negative network sentinel): accepted closes the overlay and leaves
    // focus on the card (official closePinOverlay({focusKey: profile:<id>}));
    // every 0 keeps the confirm stage and the draft with the error state.
    // A stale generation (Back cancelled the save) strands the answer —
    // resultadoPin never lands.
    { PinTarefa *t;
      clone01DefinirResposta = 1;
      atomic_store(&resultadoPin, 0);
      pinDe = 0; pinSetEtapa = 2; strcpy(pinRascunho, "1234"); strcpy(pin, "1234");
      pinErrado = pinRede = 0; pinGravando = 1;
      t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao); t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      fioDefinir(t);
      assert(atomic_load(&resultadoPin) == 1);
      perfilsel_atualizar(1.0f / 60.0f, 9000);
      assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0);
      assert(pinRascunho[0] == 0 && pin[0] == 0 && pinErrado == 0 && pinRede == 0);
      // Accepted -> the saved toast (Methods-06:36) is armed with the
      // profile's name for 2600ms (Methods-05:344-359); no fixture, so the
      // fallback name stands in. It survives one frame before the deadline
      // and is gone at it.
      assert(!strcmp(pinAvisoOk, "PIN saved for profile."));
      assert(pinAvisoOkAte == 9000 + CLONE01_PIN_TOAST_MS);
      perfilsel_atualizar(1.0f / 60.0f, 9000 + CLONE01_PIN_TOAST_MS - 1);
      assert(pinAvisoOk[0]);
      perfilsel_atualizar(1.0f / 60.0f, 9000 + CLONE01_PIN_TOAST_MS);
      assert(pinAvisoOk[0] == 0);
      clone01DefinirResposta = 0;
      atomic_store(&resultadoPin, 0);
      pinDe = 0; pinSetEtapa = 2; strcpy(pinRascunho, "1234"); strcpy(pin, "1234");
      pinErrado = pinRede = 0; pinGravando = 1;
      t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao); t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      fioDefinir(t);
      assert(atomic_load(&resultadoPin) == -1);
      perfilsel_atualizar(1.0f / 60.0f, 9016);
      assert(pinErrado == 1 && pinRede == 0 && pinGravando == 0);
      assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "1234") && pin[0] == 0);
      // Back while the save runs bumped the generation on the closed
      // overlay: the stranded worker's answer never lands.
      atomic_store(&resultadoPin, 0);
      pinErrado = pinRede = 0; pinGravando = 1;
      t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao) + 1; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      fioDefinir(t);
      assert(atomic_load(&resultadoPin) == 0);
      pinGravando = 0;
      clone01DefinirResposta = 1;
    }
    // Official handlePinOverlayKeyDown (Methods-06:170-182): Backspace and
    // Delete remove a digit; Escape/Tizen Back closes immediately, even
    // with digits typed (Legacy keeps digit-first Back).
    pinDe = 0; pinSetEtapa = 2; strcpy(pinRascunho, "1234"); strcpy(pin, "12");
    eventoPin(SDLK_BACKSPACE);
    assert(!strcmp(pin, "1") && pinSetEtapa == 2 && pinDe == 0);
    eventoPin(SDLK_DELETE);
    assert(pin[0] == 0 && pinSetEtapa == 2);
    eventoPin(SDLK_ESCAPE);
    assert(pinDe == -1 && pinSetEtapa == 0 && pinRascunho[0] == 0);
    assert(pin[0] == 0 && pinErrado == 0 && pinRede == 0);
    // The close does not care how many digits are entered.
    pinDe = 0; pinSetEtapa = 2; strcpy(pinRascunho, "1234"); strcpy(pin, "9");
    eventoPin(SDLK_AC_BACK);
    assert(pinDe == -1 && pinSetEtapa == 0 && pin[0] == 0 && pinRascunho[0] == 0);
  }
  { // 10.13 Change PIN from Profile Options (Methods-05:113-131,273-306
    // verify-change arming; Methods-06:20-49,71-95,107-115,117-143): the
    // locked profile verifies the current PIN, then the same create/confirm
    // set flow runs with the verified PIN carried into the save RPC.
    assert(!strcmp(clone01PinBotaoMudar(), "Change PIN"));
    assert(!strcmp(clone01PinTituloMudar("Yatin"), "Enter current PIN to change PIN for Yatin."));
    assert(!strcmp(clone01PinTituloMudar(""), "Enter current PIN to change PIN for profile."));
    assert(!strcmp(clone01PinSuporteMudar(), "Enter the current 4-digit PIN before setting a new one."));
    assert(!strcmp(clone01PinErroAtual(), "Current PIN is incorrect."));
    // The support line in the change stage: the verify-change copy while
    // idle, incorrectCurrent for a refused current PIN; Verifying and the
    // verify network failure are shared with the unlock overlay.
    { int v0 = verificando, g0 = pinGravando, e0 = pinErrado, r0 = pinRede,
          s0 = pinSetEtapa, m0 = pinMudar;
      verificando = 0; pinGravando = 0; pinErrado = 0; pinRede = 0;
      pinSetEtapa = 0; pinMudar = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Enter the current 4-digit PIN before setting a new one."));
      verificando = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Verifying…"));
      verificando = 0; pinRede = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Could not verify PIN. Try again."));
      pinRede = 0; pinErrado = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Current PIN is incorrect."));
      verificando = v0; pinGravando = g0; pinErrado = e0; pinRede = r0;
      pinSetEtapa = s0; pinMudar = m0;
    }
    // Without a profile row the PIN action refuses and the dialog stays
    // open (the row list recomputes on the next draw).
    cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 1;
    cloneOpcoesDefinir();
    assert(cloneOpcoesAberto == 1 && pinDe == -1 && pinMudar == 0 && pinSetEtapa == 0);
    cloneOpcoesAberto = 0; cloneOpcoesSlot = -1;
    // The locked profile's PIN action arms the verify-change stage: the
    // plain verify overlay (single-entry) in change mode.
    pinDe = 0; pin[0] = 0; pinFoco = PS_PIN_INICIO;
    pinErrado = pinRede = 0; pinRascunho[0] = 0; pinAtualTela[0] = 0;
    pinMudar = 1; pinSetEtapa = 0;
    // The 4th digit runs the verify route — the set stage's create/confirm
    // stays off (pinVerificar's pinSetEtapa guard).
    strcpy(pin, "123");
    pinDigito(4);
    assert(pinRede == 1 && pinSetEtapa == 0 && pinGravando == 0 && pinMudar == 1);
    pinRede = 0;
    // The verify RPC failing to answer (Methods-06:110-113, !verification
    // → verifyFailed): the worker maps the real perfis_verificar_pin's
    // network sentinel (-1) to the -2 state, and the change stage survives
    // for the retry. No test may call the worker itself — its RPC reaches
    // for the session — so both answers enter through the result slot.
    verificando = 1; pinErrado = 0; pinRede = 0;
    atomic_store(&resultadoPin, -2);
    perfilsel_atualizar(1.0f / 60.0f, 9200);
    assert(verificando == 0 && pinRede == 1 && pinErrado == 0);
    assert(pinMudar == 1 && pinSetEtapa == 0 && pinDe == 0 && pin[0] == 0);
    assert(!strcmp(clone01PinSuporteLinha(), "Could not verify PIN. Try again."));
    // A REFUSED current PIN (verification present, unlocked false —
    // Methods-06:114-131, incorrectCurrent): the offline RPC cannot produce
    // that answer, so the worker's refused value (-1) is placed directly
    // and the shared consumer error path runs in the change stage.
    verificando = 1; pinRede = 0; pinErrado = 0;
    atomic_store(&resultadoPin, -1);
    perfilsel_atualizar(1.0f / 60.0f, 9208);
    assert(verificando == 0 && pinErrado == 1 && pinRede == 0);
    assert(pinMudar == 1 && pinSetEtapa == 0 && pinDe == 0 && pin[0] == 0);
    assert(!strcmp(clone01PinSuporteLinha(), "Current PIN is incorrect."));
    // Methods-06:167-189 with a verify in flight: the D-pad still routes
    // (handleDpadNavigation) while entry, delete and activate stay blocked;
    // Escape/Tizen Back closes the overlay anyway, resetting the stage, the
    // draft and the carried PIN, and the generation bump strands the
    // waiting reply.
    pinDe = 0; pin[0] = 0; pinFoco = PS_PIN_INICIO;
    pinErrado = pinRede = 0; pinRascunho[0] = 0; pinAtualTela[0] = 0;
    pinMudar = 0; pinSetEtapa = 0; verificando = 1;
    atomic_store(&resultadoPin, -1);           // a reply already waiting
    eventoPin(SDLK_DOWN);
    assert(pinFoco == PS_PIN_INICIO + PS_TECLA_COLS);   // focus still moves
    eventoPin(SDLK_RIGHT);
    assert(pinFoco == PS_PIN_INICIO + PS_TECLA_COLS + 1);
    strcpy(pin, "1234");
    eventoPin(SDLK_5);
    assert(!strcmp(pin, "1234"));              // entry blocked
    eventoPin(SDLK_BACKSPACE);
    assert(!strcmp(pin, "1234"));              // delete blocked
    eventoPin(SDLK_RETURN);
    assert(!strcmp(pin, "1234") && verificando == 1);   // activate blocked
    eventoPin(SDLK_ESCAPE);                    // Back closes even in flight
    assert(pinDe == -1 && verificando == 0 && atomic_load(&resultadoPin) == 0);
    assert(pin[0] == 0 && pinMudar == 0 && pinSetEtapa == 0 && pinRascunho[0] == 0);
    assert(pinAtualTela[0] == 0 && pinErrado == 0 && pinRede == 0);
    // The change stage closes the same way.
    pinDe = 0; pinMudar = 1; verificando = 1; strcpy(pin, "9");
    strcpy(pinAtualTela, "1234");
    eventoPin(SDLK_AC_BACK);
    assert(pinDe == -1 && verificando == 0 && pinMudar == 0);
    assert(pin[0] == 0 && pinAtualTela[0] == 0 && pinErrado == 0 && pinRede == 0);
    // The accepted current PIN (Methods-06:107-115): the consumer flips the
    // same overlay into the set flow and carries the verified PIN — no
    // activation, no toast, focus back on the first key. The worker cannot
    // answer 1 offline, so the consumer is driven through its result slot.
    strcpy(pin, "1234");
    concluido = 0;
    pinDe = 0; pinMudar = 1; pinSetEtapa = 0; pinRascunho[0] = 0;
    pinAtualTela[0] = 0; pinFoco = PS_PIN_INICIO;
    verificando = 1; pinErrado = 0; pinRede = 0;
    atomic_store(&resultadoPin, 1);
    perfilsel_atualizar(1.0f / 60.0f, 9216);
    assert(verificando == 0 && pinMudar == 0 && pinSetEtapa == 1);
    assert(!strcmp(pinAtualTela, "1234") && pin[0] == 0 && pinRascunho[0] == 0);
    assert(pinErrado == 0 && pinRede == 0 && pinDe == 0 && !concluido);
    assert(pinAvisoOk[0] == 0 && pinFoco == PS_PIN_INICIO);
    // Create/confirm on the carried-over overlay, then the save: the
    // verified current PIN must reach the API as its current PIN
    // (Methods-06:27 setProfilePin(id, pin, state.currentPin)). No fixture
    // keeps the launcher itself off (asserted in 10.12), so the task is
    // filled the way pinGravar fills it — pinAtual from pinAtualTela.
    strcpy(pin, "5678");
    pinEtapaCompleta();                        // create -> confirm
    assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "5678") && pin[0] == 0);
    strcpy(pin, "5678");
    pinEtapaCompleta();                        // match -> save route
    assert(pinRede == 1 && pinGravando == 0);  // launcher refused (no fixture)
    { PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao); t->slot = pinDe; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      snprintf(t->pinAtual, sizeof t->pinAtual, "%s", pinAtualTela);
      pinRede = 0; pinGravando = 1; pinErrado = 0;
      atomic_store(&resultadoPin, 0);
      clone01DefinirResposta = 1;
      fioDefinir(t);
      assert(!strcmp(clone01DefinirAtual, "1234") && !clone01DefinirSemAtual);
      assert(atomic_load(&resultadoPin) == 1);
      perfilsel_atualizar(1.0f / 60.0f, 9232);
      assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0);
      assert(!strcmp(pinAvisoOk, "PIN saved for profile."));
      assert(pinAtualTela[0] == 0);            // the carried PIN is wiped on close
    }
    // The refused save keeps the confirm stage, the draft and the carried
    // PIN for the retry (Methods-06:39-45).
    pinDe = 0; pinSetEtapa = 2; strcpy(pinRascunho, "5678"); strcpy(pin, "5678");
    strcpy(pinAtualTela, "1234");
    pinErrado = pinRede = 0; pinGravando = 1;
    { PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao); t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      snprintf(t->pinAtual, sizeof t->pinAtual, "%s", pinAtualTela);
      clone01DefinirResposta = 0;
      atomic_store(&resultadoPin, 0);
      fioDefinir(t);
      assert(atomic_load(&resultadoPin) == -1);
      perfilsel_atualizar(1.0f / 60.0f, 9248);
      assert(pinErrado == 1 && pinRede == 0 && pinGravando == 0);
      assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "5678"));
      assert(!strcmp(pinAtualTela, "1234"));
      assert(!strcmp(clone01PinSuporteLinha(), "Could not save PIN. Try again."));
      clone01DefinirResposta = 1;
    }
    // A save that never launches leaves the same failure state (the
    // pthread_create branch itself is not harness-drivable): the typed
    // value is cleared (Methods-06:39-45), while the confirm stage, the
    // draft and the verified current PIN stay for the retry.
    strcpy(pin, "5678");
    pinGravando = 1; pinRede = 0;
    pinFalhaLancamento();
    assert(pin[0] == 0 && pinGravando == 0 && pinRede == 1);
    assert(pinSetEtapa == 2 && !strcmp(pinRascunho, "5678") && !strcmp(pinAtualTela, "1234"));
    // A plain set (10.12) still calls the API with NO current PIN.
    { PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&pinGeracao); t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "1234");
      t->pinAtual[0] = 0;
      pinDe = 0; pinSetEtapa = 2; pinGravando = 1; pinErrado = pinRede = 0;
      pinAtualTela[0] = 0;
      atomic_store(&resultadoPin, 0);
      fioDefinir(t);
      assert(clone01DefinirSemAtual == 1 && clone01DefinirAtual[0] == 0);
      assert(atomic_load(&resultadoPin) == 1);
      perfilsel_atualizar(1.0f / 60.0f, 9264);
      assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0 && pinAtualTela[0] == 0);
    }
    // Back on the change overlay clears the stage and the carried PIN
    // (closePinOverlay reset, Methods-05:308-342), with digits typed.
    pinDe = 0; pinMudar = 1; pinSetEtapa = 0;
    strcpy(pin, "12"); strcpy(pinAtualTela, "1234");
    eventoPin(SDLK_ESCAPE);
    assert(pinDe == -1 && pinMudar == 0 && pinSetEtapa == 0);
    assert(pin[0] == 0 && pinAtualTela[0] == 0 && pinErrado == 0 && pinRede == 0);
  }
  { // 10.14 Remove PIN from Profile Options (Methods-05:133-143,273-306
    // verify-remove arming; Methods-06:51-68,167-189): the protected
    // profile's third dialog row opens the single-entry overlay whose typed
    // current PIN is the whole request — perfis_remover_pin verifies and
    // clears in one boolean RPC, the lock flips on success alone and the
    // removed toast shows.
    assert(!strcmp(clone01PinBotaoRemover(), "Remove PIN"));
    assert(!strcmp(clone01PinTituloRemover("Yatin"), "Enter current PIN to remove lock for Yatin."));
    assert(!strcmp(clone01PinTituloRemover(""), "Enter current PIN to remove lock for profile."));
    assert(!strcmp(clone01PinSuporteRemover(), "Enter the current 4-digit PIN to remove this lock."));
    assert(!strcmp(clone01PinRemovida("Yatin"), "PIN lock removed for Yatin."));
    assert(!strcmp(clone01PinRemovida(""), "PIN lock removed for profile."));
    // The support line in the remove stage: the verify-remove copy while
    // idle, incorrectCurrent for a refusal, the verify network failure —
    // with the Change copies still selected beside it.
    { int v0 = verificando, g0 = pinGravando, e0 = pinErrado, r0 = pinRede,
          s0 = pinSetEtapa, m0 = pinMudar, x0 = pinRemover;
      verificando = 0; pinGravando = 0; pinErrado = 0; pinRede = 0;
      pinSetEtapa = 0; pinMudar = 0; pinRemover = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Enter the current 4-digit PIN to remove this lock."));
      // In flight the single-entry verify-remove shows Verifying
      // (Methods-03:39-43), unlike the two-entry set flow's Saving.
      pinGravando = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Verifying…"));
      pinGravando = 0; pinRemover = 0; pinSetEtapa = 2; pinGravando = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Saving…"));
      pinGravando = 0; pinSetEtapa = 0; pinRemover = 1;
      pinErrado = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Current PIN is incorrect."));
      pinErrado = 0; pinRede = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Could not verify PIN. Try again."));
      pinRede = 0; pinRemover = 0; pinMudar = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Enter the current 4-digit PIN before setting a new one."));
      pinMudar = m0; pinRemover = x0;
      verificando = v0; pinGravando = g0; pinErrado = e0; pinRede = r0;
      pinSetEtapa = s0;
    }
    // Without a profile row the Remove action refuses and the dialog stays
    // open (the row list recomputes on the next draw).
    cloneOpcoesAberto = 1; cloneOpcoesSlot = 0; cloneOpcoesFoco = 2;
    cloneOpcoesRemover();
    assert(cloneOpcoesAberto == 1 && pinDe == -1 && pinRemover == 0);
    cloneOpcoesAberto = 0; cloneOpcoesSlot = -1;
    // The protected profile's Remove action arms the verify-remove stage:
    // single-entry, no set stage, nothing carried.
    pinDe = 0; pin[0] = 0; pinFoco = PS_PIN_INICIO;
    pinErrado = pinRede = 0; pinRascunho[0] = 0; pinAtualTela[0] = 0;
    pinMudar = 0; pinRemover = 1; pinSetEtapa = 0;
    // The 4th digit launches the remove route — not the verify or set one;
    // no fixture, so the launcher refuses with the network state.
    strcpy(pin, "123");
    pinDigito(4);
    assert(pinRede == 1 && pinGravando == 0 && pinSetEtapa == 0 && pinRemover == 1);
    pinRede = 0;
    // The accepted remove (Methods-06:51-68): the worker answers through the
    // shared result slot; the lock flipped in perfis.c, the overlay closes
    // and the removed toast is armed for 2600ms. The stub records the PIN
    // the API saw.
    { PinTarefa *t = malloc(sizeof *t);
      assert(t);
      strcpy(pin, "9999");
      t->geracao = atomic_load(&pinGeracao); t->slot = pinDe; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      pinGravando = 1; pinErrado = pinRede = 0;
      atomic_store(&resultadoPin, 0);
      clone01RemoverResposta = 1;
      fioRemover(t);
      assert(!strcmp(clone01RemoverValor, "9999"));   // the typed PIN reached the API
      assert(atomic_load(&resultadoPin) == 1);
      perfilsel_atualizar(1.0f / 60.0f, 9400);
      assert(pinGravando == 0 && pinDe == -1 && pinSetEtapa == 0 && pinRemover == 0);
      assert(!strcmp(pinAvisoOk, "PIN lock removed for profile."));
      assert(pinAvisoOkAte == 9400 + CLONE01_PIN_TOAST_MS);
      perfilsel_atualizar(1.0f / 60.0f, 9400 + CLONE01_PIN_TOAST_MS);
      assert(pinAvisoOk[0] == 0);
    }
    // The refused current PIN (Methods-06:64-68): the stage stays armed with
    // incorrectCurrent, the typed value is cleared.
    { PinTarefa *t = malloc(sizeof *t);
      assert(t);
      pinDe = 0; pinRemover = 1; strcpy(pin, "1111");
      t->geracao = atomic_load(&pinGeracao); t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      pinGravando = 1; pinErrado = pinRede = 0;
      atomic_store(&resultadoPin, 0);
      clone01RemoverResposta = 0;
      fioRemover(t);
      assert(atomic_load(&resultadoPin) == -1);
      perfilsel_atualizar(1.0f / 60.0f, 9416);
      assert(pinErrado == 1 && pinRede == 0 && pinGravando == 0);
      assert(pinRemover == 1 && pinSetEtapa == 0 && pinDe == 0 && pin[0] == 0);
      assert(!strcmp(clone01PinSuporteLinha(), "Current PIN is incorrect."));
      clone01RemoverResposta = 1;
    }
    // Back while the remove runs: the overlay closes, the reply is stranded,
    // and a late SUCCESS still raises the removed toast without reopening
    // (Methods-06:167-189 close + :51-68 continue after the await; the
    // atrasado slot carries 2 = removed).
    pinAvisoOk[0] = 0;
    pinDe = 0; pinRemover = 1; strcpy(pin, "9999");
    { unsigned g = atomic_load(&pinGeracao);
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      pinGravando = 1; pinErrado = pinRede = 0;
      atomic_store(&resultadoPin, 0);
      eventoPin(SDLK_ESCAPE);                  // cancel -> record + close
      assert(pinGravando == 0 && pinDe == -1 && pinRemover == 0);
      fioRemover(t);
      assert(atomic_load(&resultadoPin) == 0 && atomic_load(&resultadoPinAtrasado) == 2);
      perfilsel_atualizar(1.0f / 60.0f, 9432);
      assert(!strcmp(pinAvisoOk, "PIN lock removed for profile."));
      assert(pinDe == -1 && pinRemover == 0);
    }
    // A late FAILURE after Back reopens nothing and toasts nothing.
    pinAvisoOk[0] = 0;
    pinDe = 0; pinRemover = 1; strcpy(pin, "9999");
    { unsigned g = atomic_load(&pinGeracao);
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      pinGravando = 1; pinErrado = pinRede = 0;
      atomic_store(&resultadoPin, 0);
      eventoPin(SDLK_ESCAPE);
      clone01RemoverResposta = 0;
      fioRemover(t);
      assert(atomic_load(&resultadoPinAtrasado) == 0);
      perfilsel_atualizar(1.0f / 60.0f, 9448);
      assert(pinAvisoOk[0] == 0 && pinDe == -1);
      clone01RemoverResposta = 1;
    }
    // A fresh remove in flight ignores the stale reply.
    pinAvisoOk[0] = 0;
    pinDe = 0; pinRemover = 1; strcpy(pin, "9999");
    { unsigned g = atomic_load(&pinGeracao);
      PinTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = g; t->slot = 0; t->indice = 0;
      snprintf(t->valor, sizeof t->valor, "%s", pin);
      pinGravando = 1; pinErrado = pinRede = 0;
      atomic_store(&resultadoPin, 0);
      eventoPin(SDLK_ESCAPE);
      pinDe = 0; pinRemover = 1; pinGravando = 1;   // a new remove arms
      fioRemover(t);
      assert(atomic_load(&resultadoPinAtrasado) == 0);
      perfilsel_atualizar(1.0f / 60.0f, 9464);
      assert(pinAvisoOk[0] == 0);
      pinGravando = 0; pinRemover = 0; pinDe = -1;
    }
    // In-flight remove keeps the D-pad moving and entry/delete/activate
    // blocked; Back still closes (Methods-06:167-189, shared machinery).
    pinDe = 0; pinRemover = 1; pin[0] = 0; pinRascunho[0] = 0;
    pinErrado = pinRede = 0; pinGravando = 1;
    pinFoco = PS_PIN_INICIO;
    eventoPin(SDLK_5);
    assert(pin[0] == 0);
    eventoPin(SDLK_DOWN);
    assert(pinFoco == PS_PIN_INICIO + PS_TECLA_COLS);
    strcpy(pin, "9");
    eventoPin(SDLK_BACKSPACE);
    assert(!strcmp(pin, "9"));
    eventoPin(SDLK_RETURN);
    assert(pinGravando == 1 && !strcmp(pin, "9"));
    eventoPin(SDLK_ESCAPE);
    assert(pinGravando == 0 && pinDe == -1 && pinRemover == 0 && pin[0] == 0);
  }
  { // 10.15 Delete + Copy Settings (Methods-05:145-186 rows, Methods-06
    // deleteProfile + verify-delete, Methods-09 copy-source dialog): the
    // official row order, the verify-delete PIN stage, the confirmation and
    // source-picker dialogs, and their worker results.
    assert(!strcmp(clone01PinTituloApagar("Yatin"), "Enter current PIN to delete Yatin."));
    assert(!strcmp(clone01PinTituloApagar(""), "Enter current PIN to delete profile."));
    assert(!strcmp(clone01PinSuporteApagar(), "Enter the current 4-digit PIN before deleting this profile."));
    assert(!strcmp(clone01OpcoesBotaoCopiar(), "Copy Settings"));
    assert(!strcmp(clone01OpcoesBotaoApagar(), "Delete"));
    assert(!strcmp(clone01ApagarTitulo(), "Delete Profile?"));
    assert(strstr(clone01ApagarSubtitulo(), "cannot be undone"));
    assert(!strcmp(clone01ApagarBotao(), "Delete Profile"));
    // Support line in the verify-delete stage: its copy idle, the shared
    // incorrectCurrent on a refusal (Methods-03/06).
    { int v0 = verificando, e0 = pinErrado, a0 = pinApagar;
      verificando = 0; pinErrado = 0; pinApagar = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Enter the current 4-digit PIN before deleting this profile."));
      pinErrado = 1;
      assert(!strcmp(clone01PinSuporteLinha(), "Current PIN is incorrect."));
      verificando = v0; pinErrado = e0; pinApagar = a0; }
    // Official buttons array order (Methods-05:113-186).
    assert(clone01OpcoesAcao(1, 1, 1, 1, 0) == CLONE01_OPCAO_EDIT);
    assert(clone01OpcoesAcao(1, 1, 1, 1, 1) == CLONE01_OPCAO_PIN);
    assert(clone01OpcoesAcao(1, 1, 1, 1, 2) == CLONE01_OPCAO_REMOVER_PIN);
    assert(clone01OpcoesAcao(1, 1, 1, 1, 3) == CLONE01_OPCAO_COPIAR);
    assert(clone01OpcoesAcao(1, 1, 1, 1, 4) == CLONE01_OPCAO_APAGAR);
    assert(clone01OpcoesAcao(1, 1, 1, 1, 5) == -1);
    assert(clone01OpcoesAcao(1, 1, 1, 1, -1) == -1);
    assert(clone01OpcoesAcao(1, 0, 1, 0, 2) == CLONE01_OPCAO_COPIAR);
    assert(clone01OpcoesAcao(1, 0, 1, 0, 3) == -1);
    assert(clone01OpcoesAcao(1, 1, 0, 0, 2) == CLONE01_OPCAO_REMOVER_PIN);
    assert(clone01OpcoesAcao(0, 0, 0, 0, 0) == CLONE01_OPCAO_EDIT);
    assert(clone01OpcoesAcao(0, 0, 0, 0, 1) == -1);
    // Without a profile fixture no row beyond Edit exists and the delete
    // focus fallback is the empty list.
    assert(cloneOpcoesLinhas(0) == 1);
    assert(cloneOpcoesTemApagar(0) == 0);
    assert(clone01FocoAposApagar(3) == -1);
    // Copy-source rows (Methods-09): credentials only with a source, Apply
    // with a source or always in setup mode, Start Fresh setup-only.
    { int tipos[8]; int n;
      n = clone01CopiaMontaLinhas(2, 0, 1, tipos);
      assert(n == 5 && tipos[0] == CLONE01_COPIA_FONTE && tipos[1] == CLONE01_COPIA_FONTE
             && tipos[2] == CLONE01_COPIA_CRED && tipos[3] == CLONE01_COPIA_APLICAR
             && tipos[4] == CLONE01_COPIA_CANCELAR);
      n = clone01CopiaMontaLinhas(2, 0, 0, tipos);
      assert(n == 3 && tipos[2] == CLONE01_COPIA_CANCELAR);
      n = clone01CopiaMontaLinhas(2, 1, 0, tipos);
      assert(n == 5 && tipos[0] == CLONE01_COPIA_NOVO && tipos[3] == CLONE01_COPIA_APLICAR);
      n = clone01CopiaMontaLinhas(2, 1, 1, tipos);
      assert(n == 6 && tipos[3] == CLONE01_COPIA_CRED && tipos[5] == CLONE01_COPIA_CANCELAR); }
    // Delete confirmation: opens armed, Back dismisses without deleting,
    // Enter reaches the worker, and its answer closes the dialog either way.
    cloneApagarAberto = 0; cloneApagarGravando = 0; atomic_store(&resultadoApagar, 0);
    cloneApagarAbrir(3);
    assert(cloneApagarAberto == 1 && cloneApagarIndice == 3 && psOpcoesSuprimir == 1);
    { SDL_Event ev; memset(&ev, 0, sizeof ev); ev.type = SDL_KEYDOWN;
      ev.key.keysym.sym = SDLK_AC_BACK;
      cloneApagarEvento(&ev); }
    assert(cloneApagarAberto == 0 && clone01ApagarIndiceVisto == 0);
    cloneApagarAbrir(3);
    { ApagarTarefa *t = malloc(sizeof *t); assert(t);
      t->geracao = atomic_load(&apagarGeracao);
      t->sessao = perfis_sessao_geracao(); t->indice = 3;
      clone01ApagarResposta = 1;
      fioApagar(t);
      assert(clone01ApagarIndiceVisto == 3);
      assert(atomic_load(&resultadoApagar) == 1);
      perfilsel_atualizar(1.0f / 60.0f, 9500);
      assert(cloneApagarAberto == 0 && cloneApagarGravando == 0); }
    cloneApagarAbrir(3);
    { ApagarTarefa *t = malloc(sizeof *t); assert(t);
      t->geracao = atomic_load(&apagarGeracao);
      t->sessao = perfis_sessao_geracao(); t->indice = 3;
      clone01ApagarResposta = 0;
      fioApagar(t);
      assert(atomic_load(&resultadoApagar) == -1);
      perfilsel_atualizar(1.0f / 60.0f, 9516);
      assert(cloneApagarAberto == 0);
      clone01ApagarResposta = 1; }
    foco = 0;
    // A verified verify-delete PIN (no profile fixture: the stage consumes
    // and clears without opening the confirmation for a missing card).
    pinApagar = 1; pinDe = 0; verificando = 1; pin[0] = 0;
    atomic_store(&resultadoPin, 1);
    perfilsel_atualizar(1.0f / 60.0f, 9532);
    assert(pinApagar == 0 && pinDe == -1 && cloneApagarAberto == 0);
    // Copy picker: target mode closes on Back; setup mode Apply writes the
    // editor draft and returns to the editor's copy field.
    cloneCopiaAberto = 0; cloneCopiaGravando = 0;
    atomic_store(&resultadoCopia, 0);
    cloneCopiaAbrir(0, 2);
    assert(cloneCopiaAberto == 1 && cloneCopiaSetup == 0 && cloneCopiaAlvo == 2);
    { SDL_Event ev; memset(&ev, 0, sizeof ev); ev.type = SDL_KEYDOWN;
      ev.key.keysym.sym = SDLK_ESCAPE;
      cloneCopiaEvento(&ev); }
    assert(cloneCopiaAberto == 0);
    foco = 0;
    cloneEditorAberto = 1; cloneEditorCriar = 1;
    cloneEditorCopiaFonte = 0; cloneEditorCopiaCred = 0;
    cloneCopiaAbrirSetup();
    assert(cloneCopiaAberto == 1 && cloneCopiaSetup == 1);
    // Rows with no fixture profiles: Start Fresh, Apply, Cancel.
    cloneCopiaAtivarLinha(1);   // Apply
    assert(cloneCopiaAberto == 0 && cloneEditorCopiaFonte == 0);
    assert(cloneEditorFoco.kind == CLONE01_EDITOR_COPY);
    cloneEditorAberto = 0; cloneEditorCriar = 0;
    // The copy worker and its result notice (Methods-09 applyProfileCopy).
    { CopiaTarefa *t = malloc(sizeof *t); assert(t);
      t->geracao = atomic_load(&copiaGeracao);
      t->sessao = perfis_sessao_geracao();
      t->origem = 1; t->destino = 3; t->cred = 1;
      clone01CopiarResposta = 1;
      fioCopiar(t);
      assert(clone01CopiarOrigem == 1 && clone01CopiarDestino == 3 && clone01CopiarCred == 1);
      assert(atomic_load(&resultadoCopia) == 1);
      cloneCopiaAberto = 1; cloneCopiaSetup = 0;
      cloneCopiaFonte = 1; cloneCopiaAlvo = 3; cloneCopiaGravando = 1;
      cloneCopiaResultadoConsome();
      assert(cloneCopiaAberto == 0 && cloneAvisoAberto == 1);
      assert(!strcmp(cloneAvisoTitulo, "Settings copied"));
      assert(strstr(cloneAvisoSubtitulo, "Profile 1"));
      assert(strstr(cloneAvisoSubtitulo, "Profile 3"));
      { SDL_Event ev; memset(&ev, 0, sizeof ev); ev.type = SDL_KEYDOWN;
        ev.key.keysym.sym = SDLK_AC_BACK;
        cloneAvisoEvento(&ev); }
      assert(cloneAvisoAberto == 0);
      foco = 0; }
    cloneCopiaAberto = 1; cloneCopiaSetup = 0;
    cloneCopiaFonte = 1; cloneCopiaAlvo = 3; cloneCopiaGravando = 1;
    atomic_store(&resultadoCopia, -1);
    cloneCopiaResultadoConsome();
    assert(cloneAvisoAberto == 1);
    assert(!strcmp(cloneAvisoTitulo, "Could not copy settings"));
    cloneAvisoFechar();
    assert(cloneAvisoAberto == 0);
    foco = 0;
  }
  { // 10.9 Add Profile + the 2026-12-02 parity measures (review rows 1, 10,
    // 10.1; profile-comparison.png). The official row has fixed card sizes
    // (components-03.css:40-113), a centered brand lockup
    // (components-02.css:360-377), the primary star dot
    // (components-03.css:226-244), no "Nothing to continue" caption, and an
    // Add Profile card wired to the real create RPC.
    assert(clone01PinTremorX(0.0f) == 0.0f);
    assert(clone01PinTremorX(PS_PIN_TREMOR_NUVIO) == 0.0f);
    assert(fabsf(clone01PinTremorX(PS_PIN_TREMOR_NUVIO * 0.82f) + 22.0f) < 0.01f);
    assert(fabsf(clone01PinTremorX(PS_PIN_TREMOR_NUVIO * 0.64f) - 18.0f) < 0.01f);
    assert(!strcmp(clone01Adicionar(), "Add Profile"));
    assert(PS_HOME_MAX == 6);
    // The add slot counts in the row: items = profiles + 1 when a slot fits
    // (Methods-01 render, canAddProfile), and the last focusable slot
    // follows it. Six profiles fill the account — no slot, no growth.
    assert(clone01Itens(0) == 0 && clone01Itens(1) == 2 && clone01Itens(3) == 4);
    assert(clone01Itens(5) == 6 && clone01Itens(6) == 6);
    assert(clone01UltimoSlot(0) == -1 && clone01UltimoSlot(1) == 1);
    assert(clone01UltimoSlot(3) == 3 && clone01UltimoSlot(5) == 5);
    assert(clone01UltimoSlot(6) == 5);      // full account: profiles only
    // components-03.css:40-113 — avatar 192 / focused 204; compact (5+
    // cards) 146 / 156; gaps 56 / 24. The count for the compact mode
    // INCLUDES the add card.
    assert(PS_HOME_AVATAR == 192.0f && PS_HOME_AV_FOCO == 204.0f);
    assert(PS_HOME_COMPACTO == 146.0f && PS_HOME_COMP_FOCO == 156.0f);
    assert(PS_HOME_VAO == 56.0f && PS_HOME_VAO_COMPACTO == 24.0f);
    assert(PS_HOME_ANEL_FOCO == 6.0f);
    assert(diametro(0) == 192.0f && diametro(3) == 192.0f && diametro(4) == 146.0f);
    assert(vaoDe(3, 192.0f) == 56.0f && vaoDe(4, 146.0f) == 24.0f);
    // Card pitch is card width + gap (304+56, compacto 248+24), not the
    // avatar diameter: avatars are centred inside their fixed cards.
    assert(PS_HOME_CARTAO == 304.0f && PS_HOME_CARTAO_COMPACTO == 248.0f);
    assert(clone01Passo(1) == 360.0f && clone01Passo(3) == 360.0f);
    assert(clone01Passo(4) == 272.0f && clone01Passo(6) == 272.0f);
    // .profile-name: 34/500 (TXT_PAINEL_TITULO), compacto 26/500
    // (TXT_PG_RELOGIO) — o 38 generico truncava "Add Profile" no compacto.
    assert(clone01NomeEstilo(1) == TXT_PAINEL_TITULO);
    assert(clone01NomeEstilo(3) == TXT_PAINEL_TITULO);
    assert(clone01NomeEstilo(4) == TXT_PG_RELOGIO);
    assert(clone01NomeEstilo(6) == TXT_PG_RELOGIO);
    // components-02.css:360-377 — the wordmark sits centered above the
    // title: 88px tall, 56px margin, aspect 1085/344.
    assert(PS_HOME_MARCA_H == 88.0f && PS_HOME_MARCA_VAO == 56.0f);
    assert(fabsf(PS_HOME_MARCA_RAZAO - 1085.0f / 344.0f) < 1e-5f);
    assert(PS_HOME_MARCAS_Y == PS_TITULO_Y - PS_HOME_MARCA_H - PS_HOME_MARCA_VAO);
    // The star dot and the "+" bars, both size variants.
    assert(PS_HOME_DOT == 52.0f && PS_HOME_DOT_COMPACTO == 42.0f);
    assert(PS_HOME_DOT_BORDA == 4.0f && PS_HOME_DOT_BORDA_C == 3.0f);
    assert(PS_HOME_DOT_X == 28.0f && PS_HOME_DOT_X_COMPACTO == 22.0f);
    assert(PS_HOME_PLUS_H == 6.0f && PS_HOME_PLUS_V == 52.0f);
    assert(PS_HOME_PLUS_H_COMPACTO == 5.0f && PS_HOME_PLUS_V_COMPACTO == 42.0f);
    // The row sits at the official height so the approved continue block
    // clears the hint line.
    assert(PS_HOME_FILA_Y == 480.0f);
    // The native-only "Nada a continuar" caption is gone under the flag,
    // whatever the continue state says.
    assert(clone01ContNada(1) == 0 && clone01ContNada(0) == 0);
    // The create editor: same shell, empty name, submit disabled until a
    // name lands (isEditorSubmitDisabled). No fixtures here, so the
    // launcher path is driven through the state the draw gate would guard.
    cloneEditorCriarAbrir();
    assert(cloneEditorAberto == 1 && cloneEditorCriar == 1 && cloneEditorSlot == -1);
    assert(cloneEditorNome[0] == 0 && cloneEditorLayout.canSubmit == 0);
    // Submit stays dead while the name is blank; activating does nothing.
    cloneEditorFoco = clone01EditorFocus(CLONE01_EDITOR_SUBMIT, 0);
    cloneEditorAtivarAlvo(CLONE01_EDITOR_SUBMIT, 0);
    assert(criarGravando == 0 && cloneEditorAberto == 1);
    // Back closes it (Methods-02 openCreateEditor / editor Back route).
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYDOWN; ev.key.repeat = 0; ev.key.keysym.sym = SDLK_ESCAPE;
      cloneEditorEvento(&ev);
      assert(cloneEditorAberto == 0 && cloneEditorCriar == 0 && cloneEditorSlot == -1);
    }
    // A typed name enables Create (the TECLADO_PRONTO route sets canSubmit;
    // the state it produces is what the submit path checks).
    cloneEditorCriarAbrir();
    strcpy(cloneEditorNome, "Convidado");
    cloneEditorLayout.canSubmit = 1;
    clone01CriarNome[0] = 0;
    cloneEditorSubmeter();
    assert(criarGravando == 1);
    assert(cloneEditorAberto == 1);        // the await owns the overlay
    // The worker runs directly here (the same function the pthread enters),
    // with the stand-in as the server. Accepted: the overlay closes and
    // focus lands on the new card (pendingFocusKey profile:<index>).
    { CriarTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&criarGeracao);
      t->sessao = perfis_sessao_geracao();
      t->indice = 0;
      snprintf(t->nome, sizeof t->nome, "%s", cloneEditorNome);
      memset(cloneEditorNome, 0, sizeof cloneEditorNome);
      cloneEditorLayout.canSubmit = 0;
      fioCriarFn(t);
      assert(atomic_load(&resultadoCriar) == 1);
      assert(!strcmp(clone01CriarNome, "Convidado"));  // the name reached the RPC
      perfilsel_atualizar(1.0f / 60.0f, 9600);
      assert(criarGravando == 0 && cloneEditorAberto == 0 && cloneEditorCriar == 0);
      assert(cloneEditorErro[0] == 0);
      assert(foco == 0);                   // the appended card (list was empty)
    }
    // Refused: the overlay STAYS with the typed name and the error line —
    // no optimistic close (submitEditor's create branch awaits the RPC).
    cloneEditorCriarAbrir();
    strcpy(cloneEditorNome, "Outro");
    cloneEditorLayout.canSubmit = 1;
    cloneEditorSubmeter();
    assert(criarGravando == 1);
    { CriarTarefa *t = malloc(sizeof *t);
      assert(t);
      t->geracao = atomic_load(&criarGeracao);
      t->sessao = perfis_sessao_geracao();
      t->indice = 0;
      snprintf(t->nome, sizeof t->nome, "%s", cloneEditorNome);
      clone01CriarResposta = 0;
      memset(cloneEditorNome, 0, sizeof cloneEditorNome);
      cloneEditorLayout.canSubmit = 0;
      fioCriarFn(t);
      assert(atomic_load(&resultadoCriar) == -1);
      perfilsel_atualizar(1.0f / 60.0f, 9616);
      assert(criarGravando == 0 && cloneEditorAberto == 1 && cloneEditorCriar == 1);
      assert(cloneEditorErro[0] != 0);     // the refusal is visible
      assert(cloneEditorNome[0] == 0);     // the draft was cleared on submit
    }
    // Back while the create runs does NOT close: the await owns the overlay,
    // exactly like the PIN saves own the PIN overlay.
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYDOWN; ev.key.repeat = 0; ev.key.keysym.sym = SDLK_ESCAPE;
      criarGravando = 1;
      cloneEditorEvento(&ev);
      assert(cloneEditorAberto == 1);
      criarGravando = 0;
      cloneEditorEvento(&ev);
      assert(cloneEditorAberto == 0 && cloneEditorCriar == 0);
      cloneEditorErro[0] = 0;
    }
    // An empty or still-loading chooser has no Add Profile target.
    preparando = 0; pinDe = -1;
    clone01CriarResposta = 1;
    foco = 0;
    perfis_esquecer();
    perfilAtivarAdd(0, 0);
    assert(!cloneEditorAberto);
    { SDL_Event ev;
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYDOWN; ev.key.keysym.sym = SDLK_RETURN;
      perfilsel_evento(&ev);
      assert(!cloneEditorAberto && psOkDesde == 0 && psOkSlot == -1);
    }
    // Right navigation clamps at the add slot, not at m-1. This host has no
    // fixtures (n = 0): no add slot exists, so RIGHT has nowhere to go —
    // the slot ceiling is negative and the focus stays put.
    foco = 0;
    { SDL_Event ev;
      int teto = clone01UltimoSlot(perfis_n());
      memset(&ev, 0, sizeof ev);
      ev.type = SDL_KEYDOWN; ev.key.repeat = 0; ev.key.keysym.sym = SDLK_RIGHT;
      perfilsel_evento(&ev);
      assert(foco == (teto > 0 ? teto : 0));
      foco = teto > 0 ? teto : 0;
      perfilsel_evento(&ev);               // clamped: no move past the ceiling
      assert(foco == (teto > 0 ? teto : 0));
    }
  }
  puts("PASS CLONE-01 profile chooser official copy");
#else
  // Legacy keeps the phone row: blank, 0, delete.
  assert(PS_PIN_VAZIO == 9 && PS_PIN_ZERO == 10 && PS_PIN_APAGAR == 11);
  assert(PS_TECLA == 96.0f && PS_TECLA_ALT == 96.0f && PS_TECLA_GAP == 18.0f);
  assert(PS_TECLA_RAIO == NV_RAIO_PILL && PS_TECLA_TXT == TXT_TITULO3);
  puts("PASS CLONE-01 legacy chooser smoke");
#endif
  return 0;
}
