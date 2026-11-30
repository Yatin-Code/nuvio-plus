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
  // components-03.css .profile-badge { margin-top: 16px }: the yellow PRIMARY
  // label clears the name by 16 px, not by the old PS_SELO_GAP * 0.5f (6 px).
  assert(clone01SeloGap() == 16.0f);
  assert(clone01SeloY(100.0f, 30.0f) == 146.0f);
  assert(clone01SeloY(100.0f, 30.0f) - (100.0f + 30.0f) == 16.0f);
  assert(clone01SeloGap() != PS_SELO_GAP * 0.5f);
  puts("PASS CLONE-01 profile chooser official copy");
#else
  puts("PASS CLONE-01 legacy chooser smoke");
#endif
  return 0;
}
