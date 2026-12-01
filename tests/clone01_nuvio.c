// CLONE-01 — focused checks for the official profile chooser copy and the
// sidebar treatment. Includes perfilsel.c so the pure helpers are exercised;
// no GL window and no network. Compiled with and without NV_TPK_NUVIO_HOME.
#include "../src/perfilsel.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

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
    // closeOptionsDialog: back/dismiss restores focus to the held profile;
    // a vanished profile falls back to the first card ("profile:1").
    assert(clone01OpcoesRestaurarFoco(2, 5) == 2);
    assert(clone01OpcoesRestaurarFoco(0, 5) == 0);
    assert(clone01OpcoesRestaurarFoco(9, 5) == 0);
    assert(clone01OpcoesRestaurarFoco(-1, 0) == -1);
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
