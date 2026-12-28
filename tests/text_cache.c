#include "gfx.h"
#include "text.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

float gfx_escala(void) { return 1.0f; }
float gfx_escala_ui(void) { return 1.0f; }
void gfx_tex_esquecer(GLuint tex) { (void)tex; }
void gfx_mini_liberar(GfxMini *mini) { (void)mini; }
int ajustes_idioma(void) { return 0; }
const char *i18n(const char *s) { return s; }
void marco(const char *nome) { (void)nome; }
int perftv_enabled, perftv_uploads;

// SDL_ttf rasterizes normally. Substitute texture IDs so no display or GPU is needed.
#undef glTexImage2D
static GLuint next_texture;
void glGenTextures(GLsizei count, GLuint *textures) {
  for (GLsizei i = 0; i < count; i++) textures[i] = ++next_texture;
}
void glBindTexture(GLenum target, GLuint texture) { (void)target; (void)texture; }
void glDeleteTextures(GLsizei count, const GLuint *textures) { (void)count; (void)textures; }
void glTexParameteri(GLenum target, GLenum name, GLint value) {
  (void)target; (void)name; (void)value;
}
void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h,
                  GLint border, GLenum format, GLenum type, const void *pixels) {
  (void)target; (void)level; (void)internal; (void)border; (void)format; (void)type;
  assert(w > 0 && h > 0 && pixels);
}

int main(int argc, char **argv) {
  assert(argc == 2);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(txt_iniciar(argv[1], 1.0f));

  char first[246], changed[246];
  memset(first, 'i', sizeof first - 1);
  first[sizeof first - 1] = '\0';
  memcpy(changed, first, sizeof first);
  memcpy(changed + 233, "WWWWWWWWWWWW", 12);

  txt_novo_quadro();
  int before = txt_rasterizadas;
  TxtLinha original = txt_linha_corta(TXT_V3_LN, first, 255, 255, 255, 255, 10000);
  assert(original.tex && original.w > 0);
  TxtLinha repeat = txt_linha_corta(TXT_V3_LN, first, 255, 255, 255, 255, 10000);
  assert(repeat.tex == original.tex && txt_rasterizadas == before + 1);

  TxtLinha other = txt_linha_corta(TXT_V3_LN, changed, 255, 255, 255, 255, 10000);
  assert(other.tex && other.tex != original.tex && other.w > original.w);

  txt_novo_quadro();
  TxtLinha narrow = txt_linha_corta(TXT_V3_LN, changed, 255, 255, 255, 255, 180);
  assert(narrow.tex && narrow.w > 0 && narrow.w <= 180);
  TxtLinha wide = txt_linha_corta(TXT_V3_LN, changed, 255, 255, 255, 255, 10000);
  assert(wide.tex == other.tex && wide.w == other.w);

  txt_encerrar();
  SDL_Quit();
  puts("text cache ok");
  return 0;
}
