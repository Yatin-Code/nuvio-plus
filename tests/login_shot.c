// CAPTURAS Row 6/7 (shared checks): login QR (carregando/ativo/expirado/
// erro), e-mail com erro, servidor personalizado (lista/entrada/revisao/
// oficial), codigo de sincronia e Watch Party (join/preview/erro/overview/
// desconectado). Sem rede: sessao/contaextra/festa sao semeados pelos
// ganchos NV_SHOT_HOOKS. Compila so com NV_TPK_NUVIO_HOME (telas da flag).
//   bash tests/login_shot.sh <dir>
#include "login.h"
#include "sessao.h"
#include "contaextra.h"
#include "festa.h"
#include "plugins.h"
#include "pluginsrota.h"
#include "nuvem.h"
#include "dados.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "logoapp.h"
#include "nvtmp.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SDL_Window *win;
static const char *saidaDir;

extern void sessao_shot_definir(int novoEstado, const char *url, const char *curto,
                                const char *manual, const char *novoErro,
                                const char *novoErroEmail);
extern void login_shot_email(const char *emailTxt, const char *senhaTxt);
extern void contaextra_shot_cena(int modo, const char *entrada, const char *erroTxt,
                                 const char *backend, int capEmail, int capTv,
                                 int capParty, int foco);
extern void festa_shot_sessao(const FestaSnapshot *snap);
extern void festa_shot_presenca(const char *memberId, int status, const char *mediaKey,
                                long behindMs, int temBehind);
extern void festa_shot_preview(const FestaPreview *prev);
extern void festa_shot_tela(int modo, const char *codigo, int erro, int desconectado);
extern void festa_shot_confirmar(int tipo, int foco);

static void salvar(const char *nome) {
  unsigned char *pix = malloc(1920 * 1080 * 4);
  SDL_Surface *s;
  char caminho[800];
  int y;
  assert(pix);
  glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
  s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  assert(s);
  for (y = 0; y < 1080; y++)
    memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
  snprintf(caminho, sizeof caminho, "%s/%s.png", saidaDir, nome);
  assert(IMG_SavePNG(s, caminho) == 0);
  SDL_FreeSurface(s); free(pix);
  printf("  %s\n", caminho);
}

typedef void (*AtualizarFn)(Uint32 agora);
typedef void (*DesenharFn)(Uint32 agora);

static void capturar(const char *nome, AtualizarFn atualizar, DesenharFn desenhar, int quadros) {
  Uint32 t0 = SDL_GetTicks();
  int i;
  for (i = 0; i < quadros; i++) {
    Uint32 agora = t0 + (Uint32)(i * 16);
    SDL_PumpEvents();
    txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6); gfx_novo_quadro();
    if (atualizar) atualizar(agora);
    glClearColor(0.051f, 0.051f, 0.051f, 1); glClear(GL_COLOR_BUFFER_BIT);
    desenhar(agora);
    if (i == quadros - 1) salvar(nome);
    SDL_GL_SwapWindow(win);
  }
}

static void atLogin(Uint32 agora) { login_atualizar(1.0f / 60.0f, agora); }
static void deLogin(Uint32 agora) { login_desenhar(agora); }
static void deFesta(Uint32 agora) { festa_desenhar(agora); }
static void dePlugins(Uint32 agora) { pluginsrota_desenhar(agora); }

static const char *QR_URL = "https://nuvio.tv/tv-login?code=0123456789abcdef0123456789abcdef";

static void cenasLogin(void) {
  // Carregando: pedindo o codigo ao servidor.
  sessao_shot_definir(SES_PEDINDO, "", "", "", "", "");
  login_iniciar();
  capturar("qr-carregando", atLogin, deLogin, 45);

  // Ativo: QR na tela com codigo curto e contagem.
  sessao_shot_definir(SES_AGUARDANDO, QR_URL, "ABC123", "nuvio.tv/tv", "", "");
  login_iniciar();
  capturar("qr-ativo", atLogin, deLogin, 60);

  // Expirado: o quadro do QR fica, o texto muda (oficial mantem o frame).
  sessao_shot_definir(SES_ERRO, QR_URL, "ABC123", "nuvio.tv/tv", "o código expirou", "");
  capturar("qr-expirado", atLogin, deLogin, 45);

  // Erro de configuracao do backend.
  sessao_shot_definir(SES_ERRO, QR_URL, "ABC123", "nuvio.tv/tv",
                      "Error: qr auth is not configured on this backend", "");
  capturar("qr-erro", atLogin, deLogin, 45);

  // E-mail: formulario com erro vindo do servidor.
  sessao_shot_definir(SES_EMAIL, "", "", "", "", "");
  login_iniciar();
  sessao_shot_definir(SES_DESLOGADO, "", "", "", "",
                      "Credenciais inválidas. Verifique o e-mail e a senha.");
  login_shot_email("voce@exemplo.com", "segredo");
  capturar("email-erro", atLogin, deLogin, 45);
}

enum { CE_LISTA_SHOT = 0, CE_ENTRADA_SHOT = 1, CE_REVISAO_SHOT = 2, CE_OFICIAL_SHOT = 3 };

static void cenasServidor(void) {
  contaextra_abrir(0);
  capturar("servidor-lista", NULL, deLogin, 45);

  contaextra_abrir(0);
  contaextra_shot_cena(CE_ENTRADA_SHOT, "bom.example",
                       "Não foi possível alcançar o endpoint de descoberta. Verifique a URL e a disponibilidade do servidor.",
                       "", 0, 0, 0, 2);
  capturar("servidor-entrada-erro", NULL, deLogin, 45);

  contaextra_abrir(0);
  contaextra_shot_cena(CE_REVISAO_SHOT, "bom.example", "", "https://bom.example.com", 1, 1, 0, 0);
  capturar("servidor-revisao", NULL, deLogin, 45);

  contaextra_abrir(0);
  contaextra_shot_cena(CE_OFICIAL_SHOT, "", "", "", 0, 0, 0, 0);
  capturar("servidor-oficial", NULL, deLogin, 45);

  contaextra_abrir(1);
  syncode_definir("ABC-123");
  capturar("sync-codigo", NULL, deLogin, 45);
}

static void esperarFesta(void) {
  int i;
  for (i = 0; i < 600 && festa_trabalho_rodando(); i++) {
    festa_atualizar(.016f, 0);
    usleep(5000);
  }
  festa_atualizar(.016f, 0);
}

static void cenasFesta(void) {
  FestaSnapshot snap;
  FestaPreview prev;
  memset(&snap, 0, sizeof snap);
  snprintf(snap.partyId, sizeof snap.partyId, "party-1");
  snprintf(snap.codigo, sizeof snap.codigo, "ABC234");
  snprintf(snap.memberId, sizeof snap.memberId, "m-me");
  snprintf(snap.hostMemberId, sizeof snap.hostMemberId, "m-host");
  snprintf(snap.mediaTitulo, sizeof snap.mediaTitulo, "Um Sonho de Liberdade");
  snprintf(snap.mediaId, sizeof snap.mediaId, "tt0111161");
  snprintf(snap.mediaTipo, sizeof snap.mediaTipo, "movie");
  snap.maxMembers = 4;
  snprintf(snap.membros[0].id, sizeof snap.membros[0].id, "m-host");
  snprintf(snap.membros[0].nome, sizeof snap.membros[0].nome, "Ana");
  snprintf(snap.membros[1].id, sizeof snap.membros[1].id, "m-me");
  snprintf(snap.membros[1].nome, sizeof snap.membros[1].nome, "Minha TV");
  snap.nMembros = 2;

  memset(&prev, 0, sizeof prev);
  snprintf(prev.mediaTitulo, sizeof prev.mediaTitulo, "Um Sonho de Liberdade");
  snprintf(prev.hostNome, sizeof prev.hostNome, "Ana");
  prev.membros = 2;
  prev.maxMembros = 4;

  festa_abrir();
  esperarFesta();
  festa_shot_sessao(NULL);
  festa_shot_tela(0, "ABC234", FESTA_OK, 0);
  festa_shot_preview(&prev);
  capturar("festa-join-preview", NULL, deFesta, 45);

  festa_shot_preview(NULL);
  festa_shot_tela(0, "", FESTA_NOTFOUND, 0);
  capturar("festa-join-erro", NULL, deFesta, 45);

  festa_shot_sessao(&snap);
  festa_shot_tela(2, "", FESTA_OK, 0);
  capturar("festa-overview", NULL, deFesta, 45);

  // Presencas do realtime: Ana assistindo a mesma media, eu atrasado.
  festa_shot_presenca("m-host", FESTA_ST_READY, "movie|tt0111161||", 0, 0);
  festa_shot_presenca("m-me", FESTA_ST_BEHIND, "movie|tt0111161||", 65000, 1);
  capturar("festa-presencas", NULL, deFesta, 45);

  // Visao do host: linhas de configuracao (so eu controlo + partilha).
  { FestaSnapshot host = snap;
    snprintf(host.memberId, sizeof host.memberId, "m-host");
    festa_shot_sessao(&host);
    festa_shot_tela(2, "", FESTA_OK, 0);
    capturar("festa-host", NULL, deFesta, 45);
  }

  festa_shot_tela(2, "", FESTA_OK, 1);
  capturar("festa-desconectado", NULL, deFesta, 45);

  // Confirmacoes do overview (partyUi showConfirmDialog): encerrar com o
  // foco em Cancelar (padrao) e no botao destrutivo, e remover membro.
  festa_shot_sessao(&snap);
  festa_shot_tela(2, "", FESTA_OK, 0);
  festa_shot_confirmar(2, 0);
  capturar("festa-confirm-encerrar", NULL, deFesta, 45);
  festa_shot_confirmar(2, 1);
  capturar("festa-confirm-encerrar-foco", NULL, deFesta, 45);
  festa_shot_confirmar(3, 0);
  capturar("festa-confirm-remover", NULL, deFesta, 45);
  festa_shot_confirmar(0, 0);
}

static unsigned long long fnvPlugins(const char *s) {
  unsigned long long h = 1469598103934665603ULL;
  for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
  return h;
}

static void teclaPlugins(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  pluginsrota_evento(&e);
}

static void cenasPlugins(void) {
  /* Confirmation of repository removal (pluginsScreen .plugins-confirm-*):
     seed the on-disk state like tests/pluginsui_shot.c, then drive the
     real rota keys: Down x3 to the repo card, Right x3 to "Remover
     repositorio", OK opens the dialog focused on "Nao". */
  const char *url = "http://127.0.0.1:9/manifest.json";
  static const char *fixture =
    "{\"name\":\"Repo Teste\",\"scrapers\":[{\"id\":\"bom\",\"name\":\"Bom\",\"filename\":\"bom.js\"}]}";
  char c[700];
  FILE *f;
  snprintf(c, sizeof c, "%s/plugins-00000000-p1.txt", dados_dir());
  f = fopen(c, "w");
  if (!f) { printf("plugins: sem fixture de disco, cena pulada\n"); return; }
  fprintf(f, "ligado\t1\nrepo\t1\tNUVIO_JS\tRepo Teste\t%s\n", url);
  fclose(f);
  snprintf(c, sizeof c, "%s/plugins-c-%016llx.txt", dados_dir(), fnvPlugins(url));
  f = fopen(c, "w");
  if (!f) { printf("plugins: sem cache de manifesto, cena pulada\n"); return; }
  fprintf(f, "//nvcache %ld\n%s", (long)time(NULL), fixture);
  fclose(f);
  plugins_iniciar();
  if (!plugins_disponivel() || plugins_n_repos() < 1) {
    printf("plugins: runtime %d repos %d, cena pulada\n",
           pluginsrota_runtime(), plugins_n_repos());
    return;
  }
  pluginsrota_abrir();
  teclaPlugins(SDLK_DOWN); teclaPlugins(SDLK_DOWN); teclaPlugins(SDLK_DOWN);
  teclaPlugins(SDLK_RIGHT); teclaPlugins(SDLK_RIGHT); teclaPlugins(SDLK_RIGHT);
  teclaPlugins(SDLK_RETURN);
  if (!pluginsrota_confirmando()) {
    printf("plugins: dialogo nao abriu (foco %d acao %d), cena pulada\n",
           pluginsrota_foco(), pluginsrota_acao());
    return;
  }
  capturar("plugins-confirm-nao", NULL, dePlugins, 45);
  teclaPlugins(SDLK_RIGHT);
  capturar("plugins-confirm-sim", NULL, dePlugins, 45);
  teclaPlugins(SDLK_ESCAPE);
}

int main(int argc, char **argv) {
  SDL_GLContext gl;
  saidaDir = argc > 1 ? argv[1] : ".";
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
  win = SDL_CreateWindow("Nuvio: capturas login/festa", SDL_WINDOWPOS_CENTERED,
                         SDL_WINDOWPOS_CENTERED, 1920, 1080,
                         SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  assert(win);
  gl = SDL_GL_CreateContext(win); assert(gl);
  SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, 1920, 1080); gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1));
  tex_iniciar(64);
  dados_iniciar(NULL);
  { const char *d = dados_dir(), *tmp = getenv("NUVIO_TESTE_DIR");
    if (!tmp || !d || strcmp(d, tmp)) { fprintf(stderr, "rode por tests/login_shot.sh\n"); return 1; } }
  nuvem_definir_servidor("https://api.nuvio.tv", "anon-captura", "https://api.nuvio.tv/tv-login");
  logoapp_iniciar("deploy/app/art");
  login_recursos("deploy/app/art");

  cenasLogin();
  cenasServidor();
  cenasFesta();
  cenasPlugins();

  tex_encerrar(); txt_encerrar(); gfx_encerrar();
  SDL_GL_DeleteContext(gl); SDL_DestroyWindow(win); SDL_Quit();
  printf("login/festa: capturas ok\n");
  return 0;
}
