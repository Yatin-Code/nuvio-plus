// Focused S018 coverage for the default clone02 shell and native fallback.
#include "../src/ajustes.c"
#include "nvtmp.h"
#include <assert.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

static void key(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  ajustes_evento(&e);
}

static int clone02_source_index(int source) {
  int i;
  for (i = 0; i < clone02SecoesN(); i++)
    if (clone02SecaoFonte(i) == source) return i;
  return -1;
}

static void remove_tree(const char *path) {
  DIR *dir = opendir(path);
  struct dirent *entry;
  if (!dir) { unlink(path); return; }
  while ((entry = readdir(dir)) != NULL) {
    char child[1400]; struct stat st;
    if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
    snprintf(child, sizeof child, "%s/%s", path, entry->d_name);
    if (lstat(child, &st) == 0 && S_ISDIR(st.st_mode)) remove_tree(child);
    else unlink(child);
  }
  closedir(dir);
  rmdir(path);
}

static void open_advanced(void) {
  int i = clone02_source_index(11);
  assert(!clone02Native && i >= 0);
  clone02Indice = i;
  clone02Zona = 1;
}

int main(void) {
  char dir[1024], failPath[1400];
  snprintf(dir, sizeof dir, "%s/nuvio-ajustes-experiencia-XXXXXX", nvt_dir());
  assert(mkdtemp(dir));
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);
  assert(!strcmp(dados_dir(), dir));
  snprintf(dirAjustes, sizeof dirAjustes, "%s", dir);

  experiencia_perfil_carregar(7);
  experiencia_escolher_essencial();
  assert(experiencia_layout_definir_settings(EXP_ESCOLHA_GRADE));
  assert(experiencia_conta_aplicar(0, 0, 1, 1, 0, 0, 0, 0) == 1);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL);
  assert(experiencia_modo_definir_settings(0) == 0);

  // Default shell: Cancel and Back leave mode, profile data, and app route intact.
  ajustes_iniciar();
  open_advanced();
  key(SDLK_RETURN);
  assert(clone02ExperienceDialog && clone02ExperienceFoco == 1);
  key(SDLK_UP);
  assert(clone02ExperienceFoco == 0);
  key(SDLK_RETURN);
  assert(!clone02ExperienceDialog && experiencia_modo() == EXP_MODO_ESSENCIAL && !sair);
  key(SDLK_RETURN);
  assert(clone02ExperienceDialog);
  key(SDLK_ESCAPE);
  assert(!clone02ExperienceDialog && experiencia_modo() == EXP_MODO_ESSENCIAL && !sair);

  // The reference dialog defaults to Confirm. The profile mode changes while
  // its chosen layout and add-on setup state remain intact after a disk reload.
  ajustes_iniciar();
  open_advanced();
  key(SDLK_RETURN);
  assert(clone02ExperienceDialog && clone02ExperienceFoco == 1);
  key(SDLK_RETURN);
  assert(!clone02ExperienceDialog && sair && experiencia_modo() == EXP_MODO_AVANCADO);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_GRADE &&
         experiencia_layout_gravado() && experiencia_addon_desprezado());
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_AVANCADO &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE && experiencia_addon_desprezado());

  // Profile 8 has independent mode state.
  experiencia_perfil_carregar(8);
  experiencia_escolher_essencial();
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_AVANCADO);

  // Native-list fallback retains its double-OK confirmation and return route.
  ajustes_iniciar();
  clone02Native = 1;
  focarOpcao(AJ_EXPERIENCIA);
  assert(focoOp == AJ_EXPERIENCIA && visivel(focoItem));
  key(SDLK_RETURN);
  assert(sairArmado == AJ_EXPERIENCIA && !sair && experiencia_modo() == EXP_MODO_AVANCADO);
  key(SDLK_RETURN);
  assert(sair && experiencia_modo() == EXP_MODO_ESSENCIAL);
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE && experiencia_addon_desprezado());

  // A failed profile-file write rolls back the mode and keeps Settings open.
  snprintf(failPath, sizeof failPath, "%s/experiencia-p7.txt.tmp", dados_dir());
  assert(mkdir(failPath, 0700) == 0);
  ajustes_iniciar();
  open_advanced();
  key(SDLK_RETURN);
  key(SDLK_RETURN);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL && !sair);
  assert(strstr(uxAviso, "Could not save"));
  assert(rmdir(failPath) == 0);

  // The account-apply path rolls back too: a blob write that cannot persist
  // leaves the profile state as it was and reports nothing applied, exactly
  // like experiencia_layout_definir_settings. Once the disk accepts the
  // write, the same keys apply and survive a reload.
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL);
  snprintf(failPath, sizeof failPath, "%s/experiencia-p7.txt.tmp", dados_dir());
  assert(mkdir(failPath, 0700) == 0);
  assert(experiencia_conta_aplicar(EXP_MODO_AVANCADO, 1, 0, 1, EXP_ESCOLHA_MODERNO, 1, 1, 1) == 0);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE && experiencia_addon_desprezado());
  assert(rmdir(failPath) == 0);
  assert(experiencia_conta_aplicar(EXP_MODO_AVANCADO, 1, 0, 1, EXP_ESCOLHA_MODERNO, 1, 1, 1) == 3);
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_AVANCADO &&
         experiencia_layout_oficial() == EXP_ESCOLHA_MODERNO && !experiencia_addon_desprezado());

  remove_tree(dir);
  SDL_Quit();
  puts("ajustes_experiencia: clone02 + native scenarios OK");
  return 0;
}
