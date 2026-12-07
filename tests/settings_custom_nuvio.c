/* Focused Custom theme workflow and persistence checks for the native shell. */
#include "../src/ajustes.c"
#include <assert.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef NV_TPK_NUVIO_HOME
void teclado_teste_texto(const char *t);
void teclado_teste_foco(int f, int c);

static void key(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  ajustes_evento(&e);
}
static void openCustom(void) {
  ajustes_iniciar();
  key(SDLK_RIGHT);
  while (clone02TemaFoco > 1) key(SDLK_LEFT);
  key(SDLK_RETURN);
  assert(teclado_aberto() && stCampo == CLONE02_CAMPO_CUSTOM && clone02Native);
  key(SDLK_LEFT);
  assert(teclado_aberto() && stCampo == CLONE02_CAMPO_CUSTOM && clone02Native);
}
static void finishKeyboard(const char *text) {
  int i;
  SDL_Event e = {0};
  teclado_teste_texto(text); teclado_teste_foco(0, 0);
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_DOWN;
  for (i = 0; i < 20; i++) teclado_evento(&e);
  e.key.keysym.sym = SDLK_RIGHT;
  teclado_evento(&e); teclado_evento(&e);
  e.key.keysym.sym = SDLK_RETURN; teclado_evento(&e);
  ajustes_atualizar(.016f, SDL_GetTicks());
}
static void confirmCancel(void) { key(SDLK_DOWN); key(SDLK_RETURN); }
static void removeTempDir(const char *path) {
  DIR *d = opendir(path); struct dirent *e; char child[1024];
  if (d) {
    while ((e = readdir(d)) != NULL) {
      if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
      snprintf(child, sizeof child, "%s/%s", path, e->d_name);
      unlink(child);
    }
    closedir(d);
  }
  rmdir(path);
}

int main(void) {
  char dir[] = "/tmp/nuvio-custom-theme-XXXXXX";
  char other[] = "/tmp/nuvio-custom-theme-other-XXXXXX";
  char savedHex[8]; float r, g, b; FILE *f; char file[8192]; size_t n;
  assert(mkdtemp(dir) && mkdtemp(other));
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir); ajustes_dir(dir); ajustes_iniciar(); assert(gravar());
  assert(CLONE02_TEMA_N == 7 && CLONE02_TEMA_ITEMS == 8);
  assert(clone02TemaAlvo(1) == AJ_TEMA_CUSTOM && clone02TemaAlvo(2) == 0 &&
         clone02TemaAlvo(8) == 6 && clone02TemaAlvo(9) == -1);
  /* Render focus uses the same zero-based card index as the draw loop. */
  clone02TemaFoco = 1;
  assert(clone02TemaItemFocado(0) && !clone02TemaItemFocado(1));
  clone02Zona = 1; clone02Acao = 0;
  clone02TemaFoco = 8;
  assert(clone02TemaItemFocado(7) && !clone02TemaItemFocado(6));
  key(SDLK_RETURN);
  assert(valor[AJ_TEMA] == 6 && clone02TemaItemFocado(7));
  ajustes_dir(dir); /* restore persisted baseline before workflow checks */
  clone02Reiniciar();
  memcpy(savedHex, temaCustomHex, sizeof savedHex);

  openCustom(); finishKeyboard("12GGAA");
  assert(teclado_aberto() && clone02Native && stCampo == CLONE02_CAMPO_CUSTOM);
  assert(!strcmp(temaCustomHex, savedHex));
  key(SDLK_ESCAPE); ajustes_atualizar(.016f, SDL_GetTicks());
  assert(!teclado_aberto() && !clone02Native && !clone02CustomConfirm);
  assert(!strcmp(temaCustomHex, savedHex));

  openCustom(); finishKeyboard("123ABC");
  assert(clone02CustomConfirm && !teclado_aberto());
  assert(!strcmp(clone02CustomRascunho, "#123ABC") && !strcmp(temaCustomHex, savedHex));
  confirmCancel();
  assert(!clone02CustomConfirm && !strcmp(temaCustomHex, savedHex));

  openCustom(); finishKeyboard("123ABC");
  assert(clone02CustomConfirm && !strcmp(temaCustomHex, savedHex));
  key(SDLK_RETURN); /* Save is initially focused. */
  assert(!clone02CustomConfirm && valor[AJ_TEMA] == AJ_TEMA_CUSTOM);
  assert(!strcmp(temaCustomHex, "#123ABC"));
  ajustes_acento(&r, &g, &b);
  assert(r > .070f && r < .071f && g > .227f && g < .229f && b > .737f && b < .740f);
  assert(ajustes_tinta_foco() == 255);
  /* Read the exact file under the runtime directory. */
  { char path[1024]; snprintf(path, sizeof path, "%s/ajustes.txt", dir); f = fopen(path, "r"); }
  assert(f); n = fread(file, 1, sizeof file - 1, f); fclose(f); file[n] = 0;
  assert(strstr(file, "customThemeColors #123ABC,#123ABC,#123ABC"));
  ajustes_dir(dir); assert(!strcmp(temaCustomHex, "#123ABC") && valor[AJ_TEMA] == AJ_TEMA_CUSTOM);
  ajustes_dir(other); assert(!strcmp(temaCustomHex, "#EC70A9"));
  puts("settings_custom_nuvio: validation, keyboard Cancel, editor Cancel/Save, focus palette and reload OK");
  SDL_Quit(); removeTempDir(dir); removeTempDir(other); return 0;
}
#else
int main(void) { assert(AJ_N_TEMAS_OPC == 24); puts("settings_custom_nuvio: flag-off palette unchanged"); return 0; }
#endif
