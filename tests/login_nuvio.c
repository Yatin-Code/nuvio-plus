// 07.1 — unified QR/email auth shell and TV remote focus.
// 07.2 — QR expiry/retry/error status and email required/error focus.
// Includes login.c so the flag-only state and real event path are tested
// without a GL window, network request, or account credential.
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int loginTestServerReady;
static int login_test_nuvem_pronta(void);
#define nuvem_pronta login_test_nuvem_pronta
#include "../src/login.c"
#undef nuvem_pronta

static int login_test_nuvem_pronta(void) { return loginTestServerReady; }

static void key(SDL_Keycode k) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  login_evento(&e);
}

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  assert(NV_LOGIN_LAYOUT_PAD == 48.0f);
  assert(NV_LOGIN_LAYOUT_GAP == 36.0f);
  assert(NV_LOGIN_CARD_W == 876.0f && NV_LOGIN_CARD_H == 852.0f);
  assert(NV_LOGIN_INPUT_H == 66.0f && NV_LOGIN_ACTION_H == 78.0f);
  assert(NV_LOGIN_SERVER_D == 58.0f);
  assert(NV_LOGIN_STATUS_RAIO == 24.0f);
  assert(NV_LOGIN_STATUS_PAD_V == 18.0f && NV_LOGIN_STATUS_PAD_H == 24.0f);

  // 07.2 — official formatDuration and status copy.
  {
    char d[16];
    nvLoginQrDuracao(600000u, d, sizeof d); assert(!strcmp(d, "10:00"));
    nvLoginQrDuracao(599000u, d, sizeof d); assert(!strcmp(d, "09:59"));
    nvLoginQrDuracao(1000u, d, sizeof d);   assert(!strcmp(d, "00:01"));
    nvLoginQrDuracao(0u, d, sizeof d);      assert(!strcmp(d, "00:00"));
  }
  assert(!strcmp(nvLoginQrStatus(SES_PEDINDO, 0), "Generating QR…"));
  assert(!strcmp(nvLoginQrStatus(SES_AGUARDANDO, 0),
                 "Waiting for approval on your phone..."));
  assert(!strcmp(nvLoginQrStatus(SES_TROCANDO, 0), "Finishing sign in…"));
  assert(!strcmp(nvLoginQrStatus(SES_LOGADO, 0), "Signed in successfully"));
  assert(!strcmp(nvLoginQrStatus(SES_ERRO, 1),
                 "QR login expired. Generate a new code."));
  assert(nvLoginQrExpirouDe(SES_ERRO, "o código expirou") == 1);
  assert(nvLoginQrExpirouDe(SES_ERRO, "HTTP 500") == 0);
  assert(nvLoginQrExpirouDe(SES_AGUARDANDO, "expired") == 0);
  // A locally expired QR must not keep drawing the stale frame/URL/countdown.
  assert(nvLoginQrMostraFrame(SES_AGUARDANDO, 0, 1) == 1);
  assert(nvLoginQrMostraFrame(SES_AGUARDANDO, 1, 1) == 0);
  assert(nvLoginQrMostraFrame(SES_AGUARDANDO, 0, 0) == 0);
  assert(nvLoginQrMostraFrame(SES_ERRO, 0, 1) == 0);
  assert(nvLoginQrMostraFrame(SES_DESLOGADO, 0, 1) == 0);
  nvLoginQrContando = 1;
  nvLoginQrInicioMs = 1000u;
  assert(nvLoginQrRestante(1000u) == NV_LOGIN_QR_EXPIRA_MS);
  assert(nvLoginQrRestante(301000u) == 300000u);
  assert(nvLoginQrRestante(601000u) == 0u);
  nvLoginQrReiniciar();
  assert(!nvLoginQrContando && !nvLoginQrExpirou && !nvLoginQrInicioMs);

  // 07.2 — the retry row shifts the QR list; the same action stays focused.
  nvLoginFoco = 1; nvLoginQrAjusteFoco(0, 1); assert(nvLoginFoco == 2);
  nvLoginFoco = 2; nvLoginQrAjusteFoco(0, 1); assert(nvLoginFoco == 3);
  nvLoginFoco = 0; nvLoginQrAjusteFoco(0, 1); assert(nvLoginFoco == 0);
  nvLoginFoco = 1; nvLoginQrAjusteFoco(1, 0); assert(nvLoginFoco == 1);
  nvLoginFoco = 2; nvLoginQrAjusteFoco(1, 0); assert(nvLoginFoco == 1);
  nvLoginFoco = 3; nvLoginQrAjusteFoco(1, 0); assert(nvLoginFoco == 2);
  nvLoginFoco = 0; nvLoginQrAjusteFoco(1, 0); assert(nvLoginFoco == 0);

  loginTestServerReady = 0;
  login_iniciar();
  assert(modo == LG_QR && nvLoginZona == NV_LOGIN_Z_MAIN);
  assert(nvLoginTipo() == NV_LOGIN_F_RETRY);
  key(SDLK_UP);
  assert(nvLoginTipo() == NV_LOGIN_F_SERVER);
  key(SDLK_UP);
  assert(nvLoginTipo() == NV_LOGIN_F_SERVER);  // clamp, no wrap
  key(SDLK_DOWN); key(SDLK_DOWN); key(SDLK_DOWN);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);    // retry -> mode -> Back
  key(SDLK_DOWN);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);    // lower clamp

  // The mode action enters email without touching the session backend.
  loginTestServerReady = 1;
  nvLoginFocarTipo(NV_LOGIN_F_MODE);
  key(SDLK_RETURN);
  assert(modo == LG_EMAIL && nvLoginTipo() == NV_LOGIN_F_EMAIL);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_PASSWORD);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_SUBMIT);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_TERMS);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_MODE);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_BACK);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_BACK);  // clamp

  // Submit consumes OK and retains the real validation path.
  key(SDLK_UP); key(SDLK_UP);  // Back -> mode -> terms
  key(SDLK_UP); key(SDLK_UP);  // terms -> submit -> password
  assert(nvLoginTipo() == NV_LOGIN_F_PASSWORD);
  nvLoginFocarTipo(NV_LOGIN_F_SUBMIT);
  key(SDLK_RETURN);
  assert(aviso[0] && foco == LE_EMAIL);
  assert(nvLoginTipo() == NV_LOGIN_F_EMAIL);  // official render focus

  // 07.2 — only the password is missing: the official render still focuses the
  // email input, while the legacy field index stays on the password.
  snprintf(email, sizeof email, "%s", "viewer@example.test");
  senha[0] = 0;
  nvLoginFocarTipo(NV_LOGIN_F_SUBMIT);
  key(SDLK_RETURN);
  assert(aviso[0] && foco == LE_SENHA);
  assert(nvLoginTipo() == NV_LOGIN_F_EMAIL);
  email[0] = 0;
  aviso[0] = 0;

  // 07.2 — a backend failure clears the waiting flag and returns focus to the
  // email input through the real update path.
  nvLoginFocarTipo(NV_LOGIN_F_SUBMIT);
  esperando = 1;
  login_atualizar(0.016f, 1000u);
  assert(!esperando);
  assert(nvLoginTipo() == NV_LOGIN_F_EMAIL);

  // The server menu is a real focus zone; its one supported action toggles
  // QR/email, while Back closes the menu without changing the route.
  nvLoginFocarTipo(NV_LOGIN_F_SERVER); key(SDLK_RETURN);
  assert(nvLoginServerAberto && nvLoginZona == NV_LOGIN_Z_SERVER);
  key(SDLK_ESCAPE);
  assert(!nvLoginServerAberto && nvLoginZona == NV_LOGIN_Z_MAIN &&
         nvLoginTipo() == NV_LOGIN_F_SERVER);
  key(SDLK_RETURN); key(SDLK_RETURN);
  assert(modo == LG_QR && !nvLoginServerAberto);

  // Back focus and QR retry use the production helpers, not test-only flags.
  nvLoginFocarTipo(NV_LOGIN_F_MODE); key(SDLK_RETURN);
  assert(modo == LG_EMAIL);
  nvLoginFocarTipo(NV_LOGIN_F_BACK); key(SDLK_RETURN);
  assert(modo == LG_QR);
  loginTestServerReady = 0;
  nvLoginFocarTipo(NV_LOGIN_F_RETRY); key(SDLK_RETURN);
  assert(sessao_estado() == SES_ERRO || sessao_estado() == SES_DESLOGADO);

  // 07.2 — retry clears the local expiry/countdown before re-requesting; with
  // no server it stays on the retry row and the status shows the real error.
  nvLoginQrExpirou = 1;
  nvLoginQrContando = 1;
  nvLoginQrInicioMs = 0;
  nvLoginFocarTipo(NV_LOGIN_F_RETRY);
  key(SDLK_RETURN);
  assert(!nvLoginQrExpirou && !nvLoginQrContando && !nvLoginQrInicioMs);
  assert(nvLoginTipo() == NV_LOGIN_F_RETRY);
  assert(nvLoginQrStatus(sessao_estado(), 0)[0]);

  // 07.2 — the update loop applies the retry-row shift and keeps the action.
  nvLoginQrTinhaRetry = 0;
  nvLoginFoco = 1;  // MODE in the list without the retry row
  login_atualizar(0.016f, 2000u);
  assert(nvLoginQrTinhaRetry == 1);
  assert(nvLoginTipo() == NV_LOGIN_F_MODE);
  puts("PASS Nuvio 07.2 login: QR status/expiry/countdown, retry reset and focus shift, email required/error focus");
#else
  // The legacy translation unit is still present and its original path is
  // compiled without any clone-only state.
  assert(login_concluido() == 0 || login_concluido() == 1);
  puts("PASS legacy login smoke (flag off)");
#endif
  return 0;
}
