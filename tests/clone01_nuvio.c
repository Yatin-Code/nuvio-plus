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
