// Capturas do PAINEL DE PAUSA (pauseOverlayEnabled) em tela cheia. Fora da
// suite (precisa de janela GL e de olho humano):
//
//   bash tests/player_pausa_shot.sh /tmp/nv-player-live-shots/pausa
//
// Variaveis: NUVIO_SHOT_VIDRO=1 liga a interface de vidro; NUVIO_SHOT_4K=1
// desenha num FBO de 3840x2160 (o drawable de uma TV que concede 4K) com o
// mesmo layout de 1920x1080 — o painel tem de cobrir a tela inteira nos dois.
// NUVIO_SHOT_CLOCK=HH:MM e NUVIO_SHOT_BACKDROP=<arquivo de fixture> fixam a
// cena para comparacoes deterministicas com o quadro oficial.
#include "catalogo.h"
#include "nvtmp.h"
#include "player.h"
#include "video.h"
#include "pausao.h"
#include "ajustes.h"
#include "faixas.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "episodios.h"
#include "streams.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GLuint fbo, fboTex;
static int LW = 1920, LH = 1080;

static void salvar(const char *nome) {
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, LW, LH, 32, SDL_PIXELFORMAT_RGBA32);
  int y; unsigned char *p, *t;
  glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
  p = s->pixels; t = malloc((size_t)s->pitch);
  for (y = 0; y < LH / 2; y++) {
    memcpy(t, p + y * s->pitch, (size_t)s->pitch);
    memcpy(p + y * s->pitch, p + (LH - 1 - y) * s->pitch, (size_t)s->pitch);
    memcpy(p + (LH - 1 - y) * s->pitch, t, (size_t)s->pitch);
  }
  free(t);
  { char png[700]; snprintf(png, sizeof png, "%s.png", nome);
    assert(IMG_SavePNG(s, png) == 0); }
  SDL_FreeSurface(s);
  printf("captura: %s.png\n", nome);
}

// Luminancia media de uma faixa horizontal do quadro salvo (para provar que o
// veu cobre a tela inteira e nao so a faixa de baixo).
static Uint32 relogio = 100000;
static void quadros(int n) {
  int i;
  for (i = 0; i < n; i++) {
    relogio += 16;
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    player_atualizar(1.f / 60, relogio);
    episodios_atualizar(1.f / 60);
    stream_folha_atualizar(1.f / 60, relogio); faixas_atualizar(1.f / 60, relogio);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, LW, LH);
    glClearColor(.62f, .66f, .74f, 1); glClear(GL_COLOR_BUFFER_BIT);   // "cena clara"
    player_desenhar(relogio);
    SDL_Delay(1);
  }
}

static void testarPausa(void) {
  SDL_Event e = {0};
  // V_LIGA uses 0=Ligado, 1=Desligado.
  assert(ajustes_shot_valor("pauseOverlayEnabled", 0));
  pausao_fechar();
  // Official PAUSE_OVERLAY_DELAY_MS is 5000ms. The first paused frame arms
  // the clock; a short stop must not show the information panel.
  pausao_atualizar(.016f, 1000, 1, -1, "", "");
  pausao_atualizar(.016f, 5999, 1, -1, "", "");
  assert(!pausao_visivel());
  pausao_atualizar(.016f, 6000, 1, -1, "", "");
  assert(pausao_visivel());
  // Direction closes the card, Back remains with player_evento's layer stack,
  // and OK asks the player to resume. Activity rearms a fresh five seconds.
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RIGHT;
  assert(pausao_evento(&e) == PAUSAO_CONSUMIU && !pausao_visivel());
  pausao_activity();
  pausao_atualizar(.016f, 6001, 1, -1, "", "");
  pausao_atualizar(.016f, 11001, 1, -1, "", "");
  assert(pausao_visivel());
  e.key.keysym.sym = SDLK_ESCAPE;
  assert(pausao_evento(&e) == PAUSAO_LIVRE && pausao_visivel());
  e.key.keysym.sym = SDLK_RETURN;
  assert(pausao_evento(&e) == PAUSAO_RETOMAR && !pausao_visivel());
  pausao_fechar();
  assert(ajustes_shot_valor("pauseOverlayEnabled", 1));
}

int main(int argc, char **argv) {
  const char *saida = argc > 1 ? argv[1] : nvt("/nv-player-live-shots/pausa");
  char nome[600];
  const char *e4 = getenv("NUVIO_SHOT_4K");
  SDL_Event ev = {0};
  if (e4 && *e4 == '1') { LW = 3840; LH = 2160; }
  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  // Mesma receita de contexto do harness r10 (build-detail-shot): GLES2 no
  // host; a janela VISIVEL evita o SEGV do llvmpipe com janela oculta.
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_Window *w = SDL_CreateWindow("Nuvio: pausa", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN); assert(w);
  SDL_GLContext gl = SDL_GL_CreateContext(w); assert(gl); SDL_GL_SetSwapInterval(0);
  glGenTextures(1, &fboTex); glBindTexture(GL_TEXTURE_2D, fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LW, LH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");
  // Idioma e acento pelo caminho de verdade, como em social_shot: portugues e
  // OCEANO (2) por padrao; NUVIO_SHOT_EN=1 e NUVIO_SHOT_THEME=<n> trocam.
  { char caminho[700]; FILE *f;
    const char *en = getenv("NUVIO_SHOT_EN"), *tema = getenv("NUVIO_SHOT_THEME");
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    f = fopen(caminho, "w"); assert(f);
    fprintf(f, "idioma %d\nselected_theme %d\n", en && *en == '1', tema && *tema ? atoi(tema) : 2);
    fclose(f);
    ajustes_dir(getenv("NUVIO_DADOS")); }
  ajustes_iniciar();
  // The official review fixture is captured at 100% UI and text scale.
  gfx_escala_ui_definir(1.0f);
  gfx_escala_txt_definir(1.0f);
  if (getenv("NUVIO_SHOT_VIDRO")) ajustes_definir_vidro(1);

  { CatItem c; memset(&c, 0, sizeof c);
    snprintf(c.tipo, sizeof c.tipo, "series");
    snprintf(c.titulo, sizeof c.titulo, "Sample title");
    // NUVIO_SHOT_BACKDROP points at the exact review fixture backdrop when
    // comparing to the official 1.4.9 capture; the package art remains default.
    { const char *fundo = getenv("NUVIO_SHOT_BACKDROP");
      snprintf(c.backdrop, sizeof c.backdrop, "%s",
               fundo && *fundo ? fundo : "deploy/app/art/19.jpg"); }
    snprintf(c.meta, sizeof c.meta, "2026");
    c.temporada = c.episodio = 1;
    snprintf(c.nomeEpisodio, sizeof c.nomeEpisodio, "Sample episode");
    snprintf(c.sinopse, sizeof c.sinopse, "Demonstration of the paused player layout.");
    snprintf(c.elenco[0].nome, sizeof c.elenco[0].nome, "Sample cast member");
    c.nElenco = 1;
    cat_definir(&c, 1); }
  player_abrir(0, NULL); player_definir_episodio(1, 1);
  player_erro_fonte(); player_limpar_erro_fonte();   // poe o player a TOCAR sem video
  // Sem um video simulado o palco fica 100% preto: o quadro do video cobre a
  // tela e o painel de pausa (veu + texto sobre o video) nao tem contra o que
  // contrastar — o r10 (player_glass_shot) simula video pelo mesmo motivo.
  { VideoSimulacao v; memset(&v, 0, sizeof v);
    v.largura = 3840; v.altura = 1606;
    video_simular(&v); }
  quadros(20);
  ev.type = SDL_KEYDOWN; ev.key.keysym.sym = SDLK_PAUSE; player_evento(&ev);   // pausa
  quadros(60);
  snprintf(nome, sizeof nome, "%s-antes-5s", saida); salvar(nome);
  // 5 s parado + a mola de entrada.
  { int i; for (i = 0; i < 6; i++) { relogio += 1000; quadros(1); } }
  quadros(90);
  assert(pausao_visivel());
  snprintf(nome, sizeof nome, "%s-painel", saida); salvar(nome);
  testarPausa();
  puts("player_pausa_shot: ok");
  return 0;
}
