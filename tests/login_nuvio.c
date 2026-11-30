// 07.1 — unified QR/email auth shell and TV remote focus.
// Includes login.c so the flag-only focus state and real event path are tested
// without a GL window, network request, or account credential.
#include <assert.h>
#include <stdio.h>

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
  puts("PASS Nuvio 07.1 login: unified shell metrics, server/mode/form/back focus, clamp, submit validation, retry");
#else
  // The legacy translation unit is still present and its original path is
  // compiled without any clone-only state.
  assert(login_concluido() == 0 || login_concluido() == 1);
  puts("PASS legacy login smoke (flag off)");
#endif
  return 0;
}
