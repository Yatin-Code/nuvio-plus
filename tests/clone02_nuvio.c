// CLONE-02 — focused checks for the opt-in 1.4.9 Settings shell (photo 09).
// Includes ajustes.c so the pure helpers are exercised; no GL window and no
// network. Compiled with and without NV_TPK_NUVIO_HOME.
#include "../src/ajustes.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  // Official SECTION_META order, truncated only in the angled TV photo.
  assert(CLONE02_N == 7);
  assert(!strcmp(clone02Entrada(0), "Account"));
  assert(!strcmp(clone02Entrada(1), "Profiles"));
  assert(!strcmp(clone02Entrada(2), "Watch party"));
  assert(!strcmp(clone02Entrada(3), "Appearance"));
  assert(!strcmp(clone02Entrada(4), "Ambient Mode"));
  assert(!strcmp(clone02Entrada(5), "Layout"));
  assert(!strcmp(clone02Entrada(6), "Content & Discovery"));
  // Watch party is the focused entry and the panel copy is the official text.
  assert(CLONE02_FOCO == 2);
  assert(!strcmp(clone02Titulo(), "Watch party"));
  assert(!strcmp(clone02Subtitulo(), "Join friends with a party code"));
  assert(!strcmp(clone02CartaoTitulo(), "Join a watch party"));
  // Six-character code hint, not a longer placeholder.
  assert(clone02CodigoTam() == 6);
  assert(!strcmp(clone02CartaoDica(),
                 "Enter the 6-character code your friend shared."));
  // CLONE-03: synthetic remote events drive the nav/content state.
  {
    int indice, zona, ok, sidebar;
    SDL_Event e = {0};
    e.type = SDL_KEYDOWN;
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(indice == 2 && zona == 0);        // starts on Watch party / nav
    e.key.keysym.sym = SDLK_UP;
    ajustes_evento(&e);
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(indice == 0 && zona == 0);        // Up clamps, no wrap
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(indice == 0);
    e.key.keysym.sym = SDLK_DOWN;
    for (int i = 0; i < 10; i++) ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(indice == CLONE02_N - 1);         // Down clamps at the last entry
    // The right panel follows the selected section, with cited official copy.
    assert(!strcmp(clone02TituloSecao(0), "Account"));
    assert(!strcmp(clone02SubtituloSecao(0), "Account and sync status"));
    assert(!strcmp(clone02TituloSecao(1), "Profiles"));
    assert(!strcmp(clone02SubtituloSecao(1), "Manage user profiles"));
    assert(!strcmp(clone02TituloSecao(2), "Watch party"));
    assert(!strcmp(clone02TituloSecao(3), "Appearance"));
    assert(!strcmp(clone02SubtituloSecao(3),
                   "Choose your color theme, font and language"));
    assert(!strcmp(clone02TituloSecao(4), "Ambient Mode"));
    assert(!strcmp(clone02TituloSecao(5), "Layout"));
    assert(!strcmp(clone02TituloSecao(6), "Content & Discovery"));
    assert(!strcmp(clone02SubtituloSecao(6),
                   "Add-ons, plugins, catalogs, and discovery sources"));
    e.key.keysym.sym = SDLK_LEFT;
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(sidebar == 1);                    // Left from nav requests sidebar
    assert(ajustes_clone03_quer_sidebar() == 1);  // one-shot request for app.c
    assert(ajustes_clone03_quer_sidebar() == 0);  // consumed once
    e.key.keysym.sym = SDLK_RIGHT;
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(zona == 1);                       // Right enters section content
    e.key.keysym.sym = SDLK_RETURN;
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(ok == 1);                         // OK is a presentation-only action
    e.key.keysym.sym = SDLK_LEFT;
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(zona == 0);                       // Left returns to nav
    e.key.keysym.sym = SDLK_RIGHT;
    ajustes_evento(&e);
    e.key.keysym.sym = SDLK_AC_BACK;
    ajustes_evento(&e);
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(sidebar == 1);                    // Back from content opens sidebar
    assert(ajustes_clone03_quer_sidebar() == 1);
    assert(ajustes_clone03_quer_sidebar() == 0);  // consumed once
  }
  // Reopening Settings resets the clone focus state behind the flag.
  ajustes_iniciar();
  { int indice, zona, ok, sidebar;
    clone02Estado(&indice, &zona, &ok, &sidebar);
    assert(indice == 2 && zona == 0 && ok == 0 && sidebar == 0); }
  puts("PASS CLONE-02 official settings shell, Watch party focus and 6-char hint");
  puts("PASS CLONE-03 nav/content D-pad clamping, Left sidebar, OK/Back");
#else
  puts("PASS CLONE-02 legacy settings smoke");
#endif
  return 0;
}
