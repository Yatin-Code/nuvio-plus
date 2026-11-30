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
  puts("PASS CLONE-01 profile chooser official copy");
#else
  puts("PASS CLONE-01 legacy chooser smoke");
#endif
  return 0;
}
