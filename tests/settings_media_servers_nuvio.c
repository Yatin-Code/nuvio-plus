// Checkpoint 27: native Media Servers routing and draft-safe connection flow.
#ifdef NV_TPK_NUVIO_HOME
#include "../src/jellyfin.h"
static char mediaTestJfAddress[512], mediaTestEmbyAddress[512];
static char mediaTestJfPreviousAddress[512], mediaTestEmbyPreviousAddress[512];
static char mediaTestJfUser[128] = "Jellyfin user";
static char mediaTestEmbyUser[128] = "Emby user";
static int mediaTestJfConnected, mediaTestEmbyConnected;
static int mediaTestJfPreviousConnected, mediaTestEmbyPreviousConnected;
static int mediaTestJfAtivo = 1, mediaTestEmbyAtivo = 1;
static int mediaTestJfToggleCalls, mediaTestEmbyToggleCalls;
static int mediaTestJfSetCalls, mediaTestEmbySetCalls;
static int mediaTestJfReloads, mediaTestEmbyReloads;
static int mediaTestJfLoginCalls, mediaTestEmbyLoginCalls;
static int mediaTestJfCancelCalls, mediaTestEmbyCancelCalls;
static int mediaTestJfEsquecerCalls, mediaTestEmbyEsquecerCalls;
static int mediaTestJfTransaction, mediaTestEmbyTransaction;
static int mediaTestJfError, mediaTestEmbyError;
static JfEstado mediaTestJfState, mediaTestEmbyState;
static JfEstado mediaTestJfPreviousState, mediaTestEmbyPreviousState;
static int mediaTestJfDefinir(const char *url);
static int mediaTestEmbyDefinir(const char *url);
static int mediaTestJfGetAtivo(void);
static int mediaTestEmbyGetAtivo(void);
static int mediaTestJfSetAtivo(int ativo);
static int mediaTestEmbySetAtivo(int ativo);
static int mediaTestJfCancelarMedia(void);
static int mediaTestEmbyCancelarMedia(void);
static void mediaTestJfCancelarEntrada(void);
static void mediaTestEmbyCancelarEntrada(void);
static const char *mediaTestJfServidor(void);
static const char *mediaTestEmbyServidor(void);
static int mediaTestJfConectado(void);
static int mediaTestEmbyConectado(void);
static JfEstado mediaTestJfEstado(char *detalhe, size_t tam);
static JfEstado mediaTestEmbyEstado(char *detalhe, size_t tam);
static int mediaTestJfUltimoErro(void);
static int mediaTestEmbyUltimoErro(void);
static const char *mediaTestJfUsuario(void);
static const char *mediaTestEmbyUsuario(void);
static int mediaTestDisponivel(void);
static void mediaTestJfRecarregar(void);
static void mediaTestEmbyRecarregar(void);
static void mediaTestJfEsquecer(void);
static void mediaTestEmbyEsquecer(void);
static int mediaTestJfEntrar(const char *usuario, char *senha);
static int mediaTestEmbyEntrar(const char *usuario, char *senha);
#define jellyfin_media_definir_servidor mediaTestJfDefinir
#define emby_media_definir_servidor mediaTestEmbyDefinir
#define jellyfin_media_ativo mediaTestJfGetAtivo
#define emby_media_ativo mediaTestEmbyGetAtivo
#define jellyfin_media_definir_ativo mediaTestJfSetAtivo
#define emby_media_definir_ativo mediaTestEmbySetAtivo
#define jellyfin_media_cancelar_conexao mediaTestJfCancelarMedia
#define emby_media_cancelar_conexao mediaTestEmbyCancelarMedia
#define jellyfin_cancelar_entrada mediaTestJfCancelarEntrada
#define emby_cancelar_entrada mediaTestEmbyCancelarEntrada
#define jellyfin_servidor_curto mediaTestJfServidor
#define emby_servidor_curto mediaTestEmbyServidor
#define jellyfin_conectado mediaTestJfConectado
#define emby_conectado mediaTestEmbyConectado
#define jellyfin_estado mediaTestJfEstado
#define emby_estado mediaTestEmbyEstado
#define jellyfin_ultimo_erro mediaTestJfUltimoErro
#define emby_ultimo_erro mediaTestEmbyUltimoErro
#define jellyfin_usuario mediaTestJfUsuario
#define emby_usuario mediaTestEmbyUsuario
#define jellyfin_disponivel mediaTestDisponivel
#define jellyfin_recarregar_bibliotecas mediaTestJfRecarregar
#define emby_recarregar_bibliotecas mediaTestEmbyRecarregar
#define jellyfin_esquecer mediaTestJfEsquecer
#define emby_esquecer mediaTestEmbyEsquecer
#define jellyfin_entrar_senha mediaTestJfEntrar
#define emby_entrar_senha mediaTestEmbyEntrar
#endif
#include "../src/ajustes.c"
#include <assert.h>
#include <sys/stat.h>

#ifdef NV_TPK_NUVIO_HOME
void teclado_teste_texto(const char *t);
void teclado_teste_foco(int f, int c);

static int mediaTestJfDefinir(const char *url) {
  snprintf(mediaTestJfPreviousAddress, sizeof mediaTestJfPreviousAddress,
           "%s", mediaTestJfAddress);
  mediaTestJfPreviousState = mediaTestJfState;
  mediaTestJfPreviousConnected = mediaTestJfConnected;
  mediaTestJfTransaction = 1;
  mediaTestJfSetCalls++;
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", url);
  mediaTestJfState = JF_EST_VERIFICANDO;
  return 1;
}
static int mediaTestEmbyDefinir(const char *url) {
  snprintf(mediaTestEmbyPreviousAddress, sizeof mediaTestEmbyPreviousAddress,
           "%s", mediaTestEmbyAddress);
  mediaTestEmbyPreviousState = mediaTestEmbyState;
  mediaTestEmbyPreviousConnected = mediaTestEmbyConnected;
  mediaTestEmbyTransaction = 1;
  mediaTestEmbySetCalls++;
  snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s", url);
  mediaTestEmbyState = JF_EST_VERIFICANDO;
  return 1;
}
static int mediaTestJfGetAtivo(void) { return mediaTestJfAtivo; }
static int mediaTestEmbyGetAtivo(void) { return mediaTestEmbyAtivo; }
static int mediaTestJfSetAtivo(int ativo) {
  assert(mediaTestJfConnected);
  mediaTestJfToggleCalls++;
  mediaTestJfAtivo = !!ativo;
  return 1;
}
static int mediaTestEmbySetAtivo(int ativo) {
  assert(mediaTestEmbyConnected);
  mediaTestEmbyToggleCalls++;
  mediaTestEmbyAtivo = !!ativo;
  return 1;
}
static int mediaTestJfCancelarMedia(void) {
  mediaTestJfCancelCalls++;
  if (mediaTestJfTransaction) {
    snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s",
             mediaTestJfPreviousAddress);
    mediaTestJfState = mediaTestJfPreviousState;
    mediaTestJfConnected = mediaTestJfPreviousConnected;
    mediaTestJfTransaction = 0;
  }
  return 1;
}
static int mediaTestEmbyCancelarMedia(void) {
  mediaTestEmbyCancelCalls++;
  if (mediaTestEmbyTransaction) {
    snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s",
             mediaTestEmbyPreviousAddress);
    mediaTestEmbyState = mediaTestEmbyPreviousState;
    mediaTestEmbyConnected = mediaTestEmbyPreviousConnected;
    mediaTestEmbyTransaction = 0;
  }
  return 1;
}
static void mediaTestJfCancelarEntrada(void) {
  if (mediaTestJfState == JF_EST_ENTRANDO)
    mediaTestJfState = JF_EST_SERVIDOR_OK;
}
static void mediaTestEmbyCancelarEntrada(void) {
  if (mediaTestEmbyState == JF_EST_ENTRANDO)
    mediaTestEmbyState = JF_EST_SERVIDOR_OK;
}
static const char *mediaTestJfServidor(void) { return mediaTestJfAddress; }
static const char *mediaTestEmbyServidor(void) { return mediaTestEmbyAddress; }
static int mediaTestJfConectado(void) { return mediaTestJfConnected; }
static int mediaTestEmbyConectado(void) { return mediaTestEmbyConnected; }
static JfEstado mediaTestJfEstado(char *detalhe, size_t tam) {
  if (detalhe && tam)
    snprintf(detalhe, tam, "%s", mediaTestJfState == JF_EST_CONECTADO ?
             "Jellyfin Test" : "");
  return mediaTestJfState;
}
static JfEstado mediaTestEmbyEstado(char *detalhe, size_t tam) {
  if (detalhe && tam)
    snprintf(detalhe, tam, "%s", mediaTestEmbyState == JF_EST_CONECTADO ?
             "Emby Test" : "");
  return mediaTestEmbyState;
}
static int mediaTestJfUltimoErro(void) { return mediaTestJfError; }
static int mediaTestEmbyUltimoErro(void) { return mediaTestEmbyError; }
static const char *mediaTestJfUsuario(void) { return mediaTestJfUser; }
static const char *mediaTestEmbyUsuario(void) { return mediaTestEmbyUser; }
static int mediaTestDisponivel(void) { return 1; }
static void mediaTestJfRecarregar(void) { mediaTestJfReloads++; }
static void mediaTestEmbyRecarregar(void) { mediaTestEmbyReloads++; }
static void mediaTestJfEsquecer(void) {
  mediaTestJfEsquecerCalls++;
  mediaTestJfAddress[0] = 0;
  mediaTestJfConnected = 0;
  mediaTestJfState = JF_EST_SEM_SERVIDOR;
}
static void mediaTestEmbyEsquecer(void) {
  mediaTestEmbyEsquecerCalls++;
  mediaTestEmbyAddress[0] = 0;
  mediaTestEmbyConnected = 0;
  mediaTestEmbyState = JF_EST_SEM_SERVIDOR;
}
static int mediaTestJfEntrar(const char *usuario, char *senha) {
  (void)usuario; mediaTestJfLoginCalls++; mediaTestJfState = JF_EST_ENTRANDO;
  memset(senha, 0, strlen(senha)); return 1;
}
static int mediaTestEmbyEntrar(const char *usuario, char *senha) {
  (void)usuario; mediaTestEmbyLoginCalls++; mediaTestEmbyState = JF_EST_ENTRANDO;
  memset(senha, 0, strlen(senha)); return 1;
}

static void app_key(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  ajustes_evento(&e);
}
// The address alphabet lays the grid out as character rows plus the last
// action row (Backspace, Clear, OK). Aim straight at OK: walking the grid
// with remote keys depends on the layer count, which the headless host
// measures differently from the TV and made this route test flaky.
static void finishKeyboard(const char *text) {
  SDL_Event e = {0};
  assert(teclado_aberto());
  teclado_teste_texto(text); teclado_teste_foco(7, 2);
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN; teclado_evento(&e);
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(!teclado_aberto());
}
static void openAdd(void) {
  clone02Indice = clone02IndiceConteudo();
  clone02Zona = 1; clone02ConteudoFoco = 0;
  app_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA);
  clone02MediaFocus = clone02MediaIndiceAdicionar();
  app_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_ADD);
}
static void media_key(SDL_Keycode key) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = key;
  clone02MediaEvento(&e);
}
static void connectMedia(void) {
  clone02MediaFocus = 5;
  media_key(SDLK_RETURN);
}
static void editDraftAddress(const char *address) {
  clone02MediaFocus = 2; app_key(SDLK_RETURN);
  assert(teclado_aberto() && stCampo == CLONE02_MEDIA_CAMPO_SERVIDOR);
  finishKeyboard(address);
  assert(!strcmp(clone02MediaEnderecoRascunho, address));
}
static void resetMediaBackend(void) {
  if (clone02MediaLoginTransacional || clone02MediaLoginPendente ||
      clone02MediaLoginIniciada) (void)clone02MediaAbortar();
  mediaTestJfAddress[0] = mediaTestEmbyAddress[0] = 0;
  mediaTestJfPreviousAddress[0] = mediaTestEmbyPreviousAddress[0] = 0;
  mediaTestJfConnected = mediaTestEmbyConnected = 0;
  mediaTestJfPreviousConnected = mediaTestEmbyPreviousConnected = 0;
  mediaTestJfAtivo = mediaTestEmbyAtivo = 1;
  mediaTestJfToggleCalls = mediaTestEmbyToggleCalls = 0;
  mediaTestJfSetCalls = mediaTestEmbySetCalls = 0;
  mediaTestJfReloads = mediaTestEmbyReloads = 0;
  mediaTestJfLoginCalls = mediaTestEmbyLoginCalls = 0;
  mediaTestJfCancelCalls = mediaTestEmbyCancelCalls = 0;
  mediaTestJfEsquecerCalls = mediaTestEmbyEsquecerCalls = 0;
  mediaTestJfTransaction = mediaTestEmbyTransaction = 0;
  mediaTestJfError = mediaTestEmbyError = 0;
  mediaTestJfState = mediaTestEmbyState = JF_EST_SEM_SERVIDOR;
  mediaTestJfPreviousState = mediaTestEmbyPreviousState = JF_EST_SEM_SERVIDOR;
  clone02MediaLoginPendente = clone02MediaLoginTransacional = 0;
  clone02MediaLoginIniciada = 0;
  clone02MediaLimparConfirmacao();
  clone02MediaReauthentication = 0;
  clone02MediaLoginProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaLoginSessao = nv_perfil_sessao_ler();
  clone02MediaErro[0] = 0;
  clone02MediaLimparRascunho();
}

int main(void) {
  char dir[1024]; int i, index;
  snprintf(dir, sizeof dir, "%s/settings", getenv("NUVIO_DADOS"));
  assert(mkdir(dir, 0700) == 0);
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  dados_iniciar(dir); ajustes_dir(dir);
  assert(ajustes_iniciar());
  resetMediaBackend(); clone02Reiniciar();

  index = clone02IndiceConteudo();
  assert(index >= 0 && !strcmp(clone02Subtitulo(index),
         "Add-ons, plugins, catalogs, and discovery sources"));
  for (i = clone02Indice; i < index; i++) app_key(SDLK_DOWN);
  app_key(SDLK_RIGHT);
  assert(clone02Indice == index && clone02Zona == 1 && clone02ConteudoFoco == 0);
  app_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA && clone02MediaFocus == 0);
  assert(clone02MediaLinhas() == 2);
  assert(!strcmp(clone02MediaLinhaTitulo(0), "Back"));
  assert(!clone02MediaLinhaIcone(0)[0] && !clone02MediaLinhaChevron(0));
  assert(!strcmp(clone02MediaLinhaTitulo(1), "Add server"));
  app_key(SDLK_ESCAPE);
  assert(clone02MediaView == CLONE02_MEDIA_FECHADA);

  // The add form stages address changes; Back discards them without touching
  // the address that was already configured for Jellyfin.
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://old.test:8096");
  openAdd();
  assert(clone02MediaLinhas() == 6);
  assert(clone02MediaRowHeight() == 124.0f);
  assert(clone02MediaRowGap() == 20.0f);
  assert(clone02MediaAddScrollFor((float)NV_TELA_H - 69.0f) == 0.0f);
  clone02MediaFocus = 5;
  assert(clone02MediaAddScrollFor(648.0f) == 346.0f);
  clone02MediaFocus = 0;
  assert(!strcmp(clone02MediaLinhaTitulo(1), "Media servers"));
  assert(!strcmp(clone02MediaLinhaValor(1), "Jellyfin"));
  assert(!clone02MediaLinhaValor(2)[0]);
  editDraftAddress("http://new.test:8096");
  assert(mediaTestJfSetCalls == 0 &&
         !strcmp(mediaTestJfAddress, "http://old.test:8096"));
  app_key(SDLK_ESCAPE);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA);
  assert(mediaTestJfSetCalls == 0 &&
         !strcmp(mediaTestJfAddress, "http://old.test:8096"));
  assert(!clone02MediaEnderecoRascunho[0]);

  // Switching the draft to Emby preserves fields. A single Connect queues
  // verification, then the normal update loop starts Emby's login when ready.
  resetMediaBackend(); clone02Reiniciar(); openAdd();
  editDraftAddress("http://emby.test:8096");
  clone02MediaFocus = 1; app_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_PICKER);
  clone02MediaFocus = 1; app_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_ADD &&
         clone02MediaProvider == CLONE02_MEDIA_EMBY);
  assert(!strcmp(clone02MediaEnderecoRascunho, "http://emby.test:8096"));
  assert(!mediaTestJfAddress[0] && !mediaTestEmbyAddress[0]);
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(mediaTestEmbySetCalls == 1 && mediaTestJfSetCalls == 0);
  assert(!strcmp(mediaTestEmbyAddress, "http://emby.test:8096"));
  assert(clone02MediaLoginPendente && clone02MediaLoginTransacional);
  assert(!mediaTestEmbyLoginCalls && !mediaTestJfLoginCalls);
  mediaTestEmbyState = JF_EST_SERVIDOR_OK;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(mediaTestEmbyLoginCalls == 1 && mediaTestJfLoginCalls == 0);
  assert(clone02MediaLoginIniciada && !clone02MediaLoginPendente);
  assert(!clone02MediaSenha[0]);
  mediaTestEmbyConnected = 1;
  mediaTestEmbyState = JF_EST_CONECTADO;
  mediaTestEmbyTransaction = 0;  // the provider committed the successful sign-in
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR);
  assert(!mediaTestEmbyReloads && !mediaTestJfReloads);

  // A connected provider selected through Add is explicit and never silently
  // reloads or overwrites the existing server.
  resetMediaBackend();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://jf.test:8096");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaView = CLONE02_MEDIA_ADD;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaUsuario[0] = clone02MediaSenha[0] = clone02MediaEnderecoRascunho[0] = 0;
  clone02MediaConectar();
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR);
  assert(mediaTestJfReloads == 0 && mediaTestJfSetCalls == 0 &&
         mediaTestJfLoginCalls == 0);
  // A connected provider gets the management rows: real backend actions only.
  assert(clone02MediaLinhas() == 5);
  assert(!strcmp(clone02MediaLinhaTitulo(0), "Back"));
  assert(!strcmp(clone02MediaLinhaTitulo(1), "Enabled"));
  assert(!strcmp(clone02MediaLinhaTitulo(2), "Refresh libraries"));
  assert(!strcmp(clone02MediaLinhaTitulo(3), "Sign in again"));
  assert(!strcmp(clone02MediaLinhaTitulo(4), "Remove server"));
  assert(!strcmp(clone02MediaLinhaValor(1), "On"));
  assert(!clone02MediaLinhaValor(2)[0]);
  { char serverName[64];
    assert(!strcmp(clone02MediaNomeServidor(CLONE02_MEDIA_JELLYFIN,
                                            serverName, sizeof serverName),
                   "Jellyfin Test")); }
  assert(!clone02MediaLinhaChevron(1) && clone02MediaLinhaChevron(2) &&
         clone02MediaLinhaChevron(3) && clone02MediaLinhaChevron(4));
  clone02MediaFocus = 3; clone02MediaConectar();
  assert(clone02MediaView == CLONE02_MEDIA_ADD);
  assert(mediaTestJfReloads == 0 && mediaTestJfSetCalls == 0);

  // The details action is explicitly "Sign in again": it keeps the connected
  // server, skips the verification setter for that same address, and submits
  // credentials exactly once through the provider login action.
  resetMediaBackend();
  snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s", "http://emby.test:8096");
  mediaTestEmbyConnected = 1; mediaTestEmbyState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_EMBY;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR;
  clone02MediaFocus = 3;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_ADD && clone02MediaReauthentication);
  assert(!strcmp(clone02MediaEnderecoRascunho, "http://emby.test:8096"));
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(mediaTestEmbyLoginCalls == 1 && !mediaTestJfLoginCalls);
  assert(mediaTestEmbySetCalls == 0 && mediaTestEmbyReloads == 0);
  assert(clone02MediaLoginIniciada && !clone02MediaLoginPendente);
  mediaTestEmbyState = JF_EST_CONECTADO;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR &&
         !clone02MediaReauthentication);

  // Verification failure restores the previously configured server and is
  // visible in the Connect row without ever starting login.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://old-jf.test:8096");
  mediaTestJfState = JF_EST_SERVIDOR_OK;
  openAdd(); editDraftAddress("http://bad-jf.test:8096");
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(mediaTestJfSetCalls == 1 && clone02MediaLoginPendente);
  mediaTestJfError = JF_ERR_FORMATO; mediaTestJfState = JF_EST_ERRO;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(mediaTestJfCancelCalls == 1 && !mediaTestJfLoginCalls);
  assert(!strcmp(mediaTestJfAddress, "http://old-jf.test:8096"));
  assert(clone02MediaLinhaValor(5)[0] && !clone02MediaLoginPendente);

  // Back while a new server is being checked cancels the transaction and
  // preserves the old account before leaving the Media Servers route.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://saved-jf.test:8096");
  mediaTestJfState = JF_EST_SERVIDOR_OK;
  openAdd(); editDraftAddress("http://candidate-jf.test:8096");
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(clone02MediaLoginPendente && mediaTestJfTransaction);
  clone02MediaNative = 1;
  assert(clone02MediaBackEvent());
  assert(mediaTestJfCancelCalls == 1 && !mediaTestJfLoginCalls);
  assert(!strcmp(mediaTestJfAddress, "http://saved-jf.test:8096"));
  clone02MediaFechar();
  assert(clone02MediaView == CLONE02_MEDIA_FECHADA);

  // A profile-session change while verification is in flight rolls back the
  // outgoing profile and drops its credentials before any login can start.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s", "http://saved-em.test:8096");
  mediaTestEmbyState = JF_EST_SERVIDOR_OK;
  openAdd(); editDraftAddress("http://candidate-em.test:8096");
  clone02MediaFocus = 1; media_key(SDLK_RETURN);
  clone02MediaFocus = 1; media_key(SDLK_RETURN);
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(mediaTestEmbySetCalls == 1 && clone02MediaLoginPendente);
  clone02MediaLoginSessao = (NvPerfilSessao)~(uint64_t)0;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(mediaTestEmbyCancelCalls == 1 && !mediaTestEmbyLoginCalls);
  assert(!strcmp(mediaTestEmbyAddress, "http://saved-em.test:8096"));
  assert(clone02MediaView == CLONE02_MEDIA_FECHADA && !clone02MediaSenha[0]);

  // Back during the queued password request also fences its eventual result
  // and restores the old server before the Settings route can close.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://saved-jf.test:8096");
  mediaTestJfState = JF_EST_SERVIDOR_OK;
  openAdd(); editDraftAddress("http://candidate-jf.test:8096");
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  mediaTestJfState = JF_EST_SERVIDOR_OK;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(mediaTestJfLoginCalls == 1 && clone02MediaLoginIniciada &&
         mediaTestJfTransaction);
  clone02MediaNative = 1;
  assert(clone02MediaBackEvent());
  assert(mediaTestJfCancelCalls == 1 && !mediaTestJfTransaction);
  assert(!strcmp(mediaTestJfAddress, "http://saved-jf.test:8096"));
  clone02MediaFechar();

  // Changing provider during verification also aborts and restores the
  // pending provider before carrying the staged form into the picker.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://saved-jf.test:8096");
  mediaTestJfState = JF_EST_SERVIDOR_OK;
  openAdd(); editDraftAddress("http://candidate-jf.test:8096");
  snprintf(clone02MediaUsuario, sizeof clone02MediaUsuario, "%s", "ada");
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  clone02MediaAbrirPicker();
  assert(mediaTestJfCancelCalls == 1 && !strcmp(mediaTestJfAddress, "http://saved-jf.test:8096"));
  clone02MediaFocus = 1; media_key(SDLK_RETURN);
  assert(clone02MediaProvider == CLONE02_MEDIA_EMBY &&
         !strcmp(clone02MediaEnderecoRascunho, "http://candidate-jf.test:8096"));

  // The connected management screen drives the real backend actions: Enabled
  // only gates eligibility and keeps the account, Refresh still targets the
  // selected provider while disabled, and Back returns to the list.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://jf.test:8096");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR;
  clone02MediaFocus = 1;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR);
  assert(mediaTestJfToggleCalls == 1 && !mediaTestJfAtivo);
  assert(mediaTestJfConnected && !strcmp(mediaTestJfAddress, "http://jf.test:8096"));
  assert(mediaTestJfReloads == 0 && mediaTestJfSetCalls == 0 &&
         mediaTestJfLoginCalls == 0 && mediaTestJfCancelCalls == 0 &&
         mediaTestJfEsquecerCalls == 0);
  assert(!strcmp(clone02MediaLinhaValor(1), "Off"));
  clone02MediaFocus = 2;
  media_key(SDLK_RETURN);
  assert(mediaTestJfReloads == 1 && mediaTestEmbyReloads == 0);
  clone02MediaFocus = 1;
  media_key(SDLK_RETURN);
  assert(mediaTestJfToggleCalls == 2 && mediaTestJfAtivo);
  assert(!strcmp(clone02MediaLinhaValor(1), "On"));
  media_key(SDLK_ESCAPE);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA &&
         clone02MediaFocus == clone02MediaIndiceProvedor(CLONE02_MEDIA_JELLYFIN));
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR && clone02MediaFocus == 1);

  // Remove asks first with Cancel selected; Back, Esc, Left, and OK on Cancel
  // all keep the account and return to the provider screen.
  media_key(SDLK_DOWN);
  media_key(SDLK_DOWN);
  media_key(SDLK_DOWN);
  assert(clone02MediaFocus == 4);
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA && clone02MediaFocus == 1);
  assert(clone02MediaConfirmFocusUnderlay == 4);
  assert(clone02MediaLinhas() == 2);
  assert(!strcmp(clone02MediaLinhaTitulo(0), "Remove server"));
  assert(!strcmp(clone02MediaLinhaTitulo(1), "Cancel"));
  assert(!clone02MediaLinhaChevron(0) && !clone02MediaLinhaChevron(1));
  media_key(SDLK_UP);
  assert(clone02MediaFocus == 0);
  media_key(SDLK_ESCAPE);
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR && clone02MediaFocus == 4);
  assert(mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected &&
         !strcmp(mediaTestJfAddress, "http://jf.test:8096"));
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA && clone02MediaFocus == 1);
  media_key(SDLK_LEFT);
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR && clone02MediaFocus == 4);
  assert(mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected);
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA && clone02MediaFocus == 1);
  clone02MediaNative = 1;
  assert(clone02MediaBackEvent());
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR && clone02MediaFocus == 4);
  assert(mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected);
  clone02MediaFocus = 4;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA && clone02MediaFocus == 1);
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR && clone02MediaFocus == 4);
  assert(mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected);

  // Confirming removal signs out through the provider action and lands on the
  // list with the Add-server row focused, with the account really gone.
  clone02MediaFocus = 4;
  media_key(SDLK_RETURN);
  media_key(SDLK_UP);
  assert(clone02MediaFocus == 0);
  media_key(SDLK_RETURN);
  assert(mediaTestJfEsquecerCalls == 1 && mediaTestEmbyEsquecerCalls == 0);
  assert(!mediaTestJfConnected && !mediaTestJfAddress[0]);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA);
  assert(clone02MediaFocus == clone02MediaIndiceAdicionar());
  assert(clone02MediaLinhas() == 2);
  assert(!strcmp(clone02MediaLinhaTitulo(1), "Add server"));

  // The confirmation belongs to the profile session and visible server
  // account captured when it opened. A profile switch closes it before OK.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://old-profile.test:8096");
  snprintf(mediaTestJfUser, sizeof mediaTestJfUser, "%s", "Ada");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR; clone02MediaFocus = 4;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA &&
         clone02MediaConfirmProvider == CLONE02_MEDIA_JELLYFIN);
  perfis_invalidar_sessao();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://new-profile.test:8096");
  snprintf(mediaTestJfUser, sizeof mediaTestJfUser, "%s", "Grace");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaFocus = 0;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA);
  assert(mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected &&
         !strcmp(mediaTestJfAddress, "http://new-profile.test:8096") &&
         !strcmp(mediaTestJfUser, "Grace"));

  // A same-session account change also invalidates the old confirmation.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://jf.test:8096");
  snprintf(mediaTestJfUser, sizeof mediaTestJfUser, "%s", "Ada");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR; clone02MediaFocus = 4;
  media_key(SDLK_RETURN);
  snprintf(mediaTestJfUser, sizeof mediaTestJfUser, "%s", "Grace");
  clone02MediaFocus = 0;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA &&
         mediaTestJfEsquecerCalls == 0 && mediaTestJfConnected &&
         !strcmp(mediaTestJfUser, "Grace"));

  // Switching provider while the dialog is open cannot remove the new target.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://jf.test:8096");
  snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s", "http://emby.test:8096");
  mediaTestJfConnected = mediaTestEmbyConnected = 1;
  mediaTestJfState = mediaTestEmbyState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR; clone02MediaFocus = 4;
  media_key(SDLK_RETURN);
  clone02MediaProvider = CLONE02_MEDIA_EMBY;
  clone02MediaFocus = 0;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA &&
         mediaTestJfEsquecerCalls == 0 && mediaTestEmbyEsquecerCalls == 0 &&
         mediaTestJfConnected && mediaTestEmbyConnected &&
         clone02MediaFocus == clone02MediaIndiceProvedor(CLONE02_MEDIA_EMBY));

  // Sign in again dispatches to Jellyfin without changing its saved address.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestJfAddress, sizeof mediaTestJfAddress, "%s", "http://jf.test:8096");
  mediaTestJfConnected = 1; mediaTestJfState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_JELLYFIN;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR;
  clone02MediaFocus = 3;
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_ADD && clone02MediaReauthentication);
  snprintf(clone02MediaSenha, sizeof clone02MediaSenha, "%s", "test-only");
  connectMedia();
  assert(mediaTestJfLoginCalls == 1 && !mediaTestEmbyLoginCalls);
  assert(mediaTestJfSetCalls == 0 && mediaTestJfReloads == 0);
  assert(clone02MediaLoginIniciada && !clone02MediaLoginPendente);
  mediaTestJfState = JF_EST_CONECTADO;
  ajustes_atualizar(.016f, SDL_GetTicks());
  assert(clone02MediaView == CLONE02_MEDIA_PROVEDOR &&
         !clone02MediaReauthentication);

  // The Emby screen refreshes and removes through the Emby backend only.
  resetMediaBackend(); clone02Reiniciar();
  snprintf(mediaTestEmbyAddress, sizeof mediaTestEmbyAddress, "%s", "http://emby.test:8096");
  mediaTestEmbyConnected = 1; mediaTestEmbyState = JF_EST_CONECTADO;
  clone02MediaProvider = CLONE02_MEDIA_EMBY;
  clone02MediaView = CLONE02_MEDIA_PROVEDOR;
  clone02MediaFocus = 2;
  media_key(SDLK_RETURN);
  assert(mediaTestEmbyReloads == 1 && mediaTestJfReloads == 0);
  media_key(SDLK_DOWN);
  media_key(SDLK_DOWN);
  assert(clone02MediaFocus == 4);
  media_key(SDLK_RETURN);
  assert(clone02MediaView == CLONE02_MEDIA_CONFIRMA && clone02MediaFocus == 1);
  media_key(SDLK_UP);
  media_key(SDLK_RETURN);
  assert(mediaTestEmbyEsquecerCalls == 1 && mediaTestJfEsquecerCalls == 0);
  assert(!mediaTestEmbyConnected && !mediaTestEmbyAddress[0]);
  assert(clone02MediaView == CLONE02_MEDIA_LISTA);

  assert(!clone02Native);
  puts("settings_media_servers_nuvio: route, async provider login, reauthentication, connected management actions, Back and confirmation OK");
  SDL_Quit(); return 0;
}
#else
int main(void) {
  puts("settings_media_servers_nuvio: Legacy flag-off smoke OK");
  return 0;
}
#endif
