// 07.1 — official QR/email auth shell and TV remote focus.
// 07.2 — QR expiry/retry status and email required/error focus.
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
  int i;
  assert(NV_LOGIN_LAYOUT_PAD == 48.0f);
  assert(NV_LOGIN_LAYOUT_GAP == 36.0f);
  assert(NV_LOGIN_CARD_W == 876.0f && NV_LOGIN_CARD_H == 852.0f);
  assert(NV_LOGIN_CARD_PAD_X == 34.0f);
  assert(NV_LOGIN_CARD_PAD_TOP == 46.0f && NV_LOGIN_CARD_PAD_BOTTOM == 34.0f);
  assert(NV_LOGIN_INPUT_H == 66.0f && NV_LOGIN_ACTION_H == 78.0f);
  assert(NV_LOGIN_SERVER_D == 58.0f);
  assert(NV_LOGIN_QR_LADO == 360.0f && NV_LOGIN_QR_PAD == 18.0f);
  assert(NV_LOGIN_FORM_W == 560.0f);
  assert(NV_LOGIN_BG == 0.05098f);
  assert(NV_LOGIN_STATUS_RAIO == 24.0f);
  assert(NV_LOGIN_STATUS_PAD_V == 18.0f && NV_LOGIN_STATUS_PAD_H == 24.0f);

  // 07.2 — official formatDuration and status copy (PT source; text.c
  // translates it to EN and the other shipped languages).
  {
    char d[16];
    nvLoginQrDuracao(600000u, d, sizeof d); assert(!strcmp(d, "10:00"));
    nvLoginQrDuracao(599000u, d, sizeof d); assert(!strcmp(d, "09:59"));
    nvLoginQrDuracao(1000u, d, sizeof d);   assert(!strcmp(d, "00:01"));
    nvLoginQrDuracao(0u, d, sizeof d);      assert(!strcmp(d, "00:00"));
  }
  assert(!strcmp(nvLoginQrStatus(SES_PEDINDO, 0), "Gerando QR Code…"));
  assert(!strcmp(nvLoginQrStatus(SES_AGUARDANDO, 0),
                 "Escaneie o QR Code ou digite o código curto no navegador."));
  assert(!strcmp(nvLoginQrStatus(SES_TROCANDO, 0), "Finalizando acesso…"));
  assert(!strcmp(nvLoginQrStatus(SES_LOGADO, 0), "Login realizado com sucesso"));
  assert(!strcmp(nvLoginQrStatus(SES_ERRO, 1),
                 "O QR Code expirou. Gere um novo código."));
  assert(nvLoginQrExpirouDe(SES_ERRO, "o código expirou") == 1);
  assert(nvLoginQrExpirouDe(SES_ERRO, "HTTP 500") == 0);
  assert(nvLoginQrExpirouDe(SES_AGUARDANDO, "expired") == 0);

  // 07.2 — official keeps the rendered QR frame on screen after expiry; only
  // the status copy changes. A new request (PEDINDO) clears it.
  assert(nvLoginQrMostraFrame(1, SES_AGUARDANDO) == 1);
  assert(nvLoginQrMostraFrame(1, SES_ERRO) == 1);
  assert(nvLoginQrMostraFrame(1, SES_DESLOGADO) == 1);
  assert(nvLoginQrMostraFrame(0, SES_AGUARDANDO) == 0);
  assert(nvLoginQrMostraFrame(1, SES_PEDINDO) == 0);
  assert(nvLoginQrMostraFrame(1, SES_TROCANDO) == 0);
  assert(nvLoginQrMostraFrame(1, SES_LOGADO) == 0);
  nvLoginQrContando = 1;
  nvLoginQrInicioMs = 1000u;
  assert(nvLoginQrRestante(1000u) == 300000u);
  assert(nvLoginQrRestante(151000u) == 150000u);
  assert(nvLoginQrRestante(301000u) == 0u);
  nvLoginQrReiniciar();
  assert(!nvLoginQrContando && !nvLoginQrExpirou && !nvLoginQrInicioMs);
  assert(!nvLoginQrTemUrl && !nvLoginQrCodigo[0]);

  // 07.2 — the code line is the official label, not the raw login URL. The
  // label is looked up through i18n (host build defaults to English), so check
  // the shape: one %s, the code embedded, a non-empty label, no URL.
  {
    char linha[96];
    const char *rotulo = i18n("Código: %s");
    assert(rotulo && rotulo[0]);
    assert(strstr(rotulo, "%s") != NULL);
    snprintf(nvLoginQrCodigo, sizeof nvLoginQrCodigo, "%s", "ABCD1234");
    snprintf(linha, sizeof linha, rotulo, nvLoginQrCodigo);
    assert(strstr(linha, "ABCD1234") != NULL);
    assert(strlen(linha) > strlen("ABCD1234"));
    assert(!strstr(linha, "http"));
    nvLoginQrCodigo[0] = 0;
  }

  // 07.2 — horizontal action order: QR = Refresh QR, Back. Email = Back only.
  modo = LG_QR;
  assert(nvLoginAcaoN() == 2);
  assert(nvLoginAcaoTipo(0) == NV_LOGIN_F_REFRESH);
  assert(nvLoginAcaoTipo(1) == NV_LOGIN_F_BACK);
  assert(!strcmp(nvLoginAcaoRotulo(0), "Atualizar QR Code"));
  assert(!strcmp(nvLoginAcaoRotulo(1), "Voltar"));
  modo = LG_EMAIL;
  assert(nvLoginAcaoN() == 1 && nvLoginAcaoTipo(0) == NV_LOGIN_F_BACK);

  loginTestServerReady = 0;
  login_iniciar();
  assert(modo == LG_QR && nvLoginZona == NV_LOGIN_Z_MAIN);
  assert(nvLoginN() == 4);
  assert(nvLoginTipo() == NV_LOGIN_F_REFRESH);  // official initial focus
  key(SDLK_RIGHT);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);
  key(SDLK_LEFT);
  assert(nvLoginTipo() == NV_LOGIN_F_REFRESH);
  key(SDLK_UP);
  assert(nvLoginTipo() == NV_LOGIN_F_TERMS);
  key(SDLK_UP);
  assert(nvLoginTipo() == NV_LOGIN_F_SERVER);
  key(SDLK_UP);
  assert(nvLoginTipo() == NV_LOGIN_F_SERVER);  // clamp, no wrap
  key(SDLK_DOWN);
  assert(nvLoginTipo() == NV_LOGIN_F_TERMS);
  key(SDLK_DOWN);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);    // terms -> nearest button
  key(SDLK_DOWN);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);    // lower clamp
  // No on-card email button on the official server: the QR focus list has no
  // email/submit entry at all.
  for (i = 0; i < 4; i++) {
    nvLoginFoco = i;
    assert(nvLoginTipo() != NV_LOGIN_F_EMAIL);
    assert(nvLoginTipo() != NV_LOGIN_F_SUBMIT);
  }

  // The server menu is a real focus zone; its one supported action toggles
  // QR/email, while Back closes the menu without changing the route.
  nvLoginFocarTipo(NV_LOGIN_F_SERVER); key(SDLK_RETURN);
  assert(nvLoginServerAberto && nvLoginZona == NV_LOGIN_Z_SERVER);
  key(SDLK_ESCAPE);
  assert(!nvLoginServerAberto && nvLoginZona == NV_LOGIN_Z_MAIN &&
         nvLoginTipo() == NV_LOGIN_F_SERVER);

  // The email form stays reachable for the custom-server route through the
  // menu, and its focus order has no QR refresh.
  loginTestServerReady = 1;
  nvLoginFocarTipo(NV_LOGIN_F_SERVER); key(SDLK_RETURN); key(SDLK_RETURN);
  assert(modo == LG_EMAIL && !nvLoginServerAberto);
  assert(nvLoginN() == 6 && nvLoginTipo() == NV_LOGIN_F_EMAIL);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_PASSWORD);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_SUBMIT);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_TERMS);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_BACK);
  key(SDLK_DOWN); assert(nvLoginTipo() == NV_LOGIN_F_BACK);  // clamp

  // Submit consumes OK and retains the real validation path.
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

  // Back returns to the QR surface and focuses the official Refresh action.
  nvLoginFocarTipo(NV_LOGIN_F_BACK); key(SDLK_RETURN);
  assert(modo == LG_QR && nvLoginTipo() == NV_LOGIN_F_REFRESH);

  // 07.2 — Refresh restarts the flow and clears the local expiry/countdown and
  // the cached code; with no server it lands on the real error state.
  loginTestServerReady = 0;
  nvLoginQrTemUrl = 1;
  nvLoginQrExpirou = 1;
  nvLoginQrContando = 1;
  nvLoginQrInicioMs = 0;
  snprintf(nvLoginQrCodigo, sizeof nvLoginQrCodigo, "%s", "ABCD1234");
  nvLoginFocarTipo(NV_LOGIN_F_REFRESH);
  key(SDLK_RETURN);
  assert(!nvLoginQrTemUrl && !nvLoginQrExpirou && !nvLoginQrContando &&
         !nvLoginQrInicioMs && !nvLoginQrCodigo[0]);
  assert(sessao_estado() == SES_ERRO || sessao_estado() == SES_DESLOGADO);
  assert(nvLoginQrStatus(sessao_estado(), 0)[0]);

  assert(SDL_InitSubSystem(SDL_INIT_EVENTS) == 0);
  key(SDLK_RIGHT);
  assert(nvLoginTipo() == NV_LOGIN_F_BACK);
  key(SDLK_RETURN);
  SDL_Event sair;
  assert(SDL_PeepEvents(&sair, 1, SDL_GETEVENT, SDL_QUIT, SDL_QUIT) == 1);
  key(SDLK_ESCAPE);
  assert(SDL_PeepEvents(&sair, 1, SDL_GETEVENT, SDL_QUIT, SDL_QUIT) == 1);
  SDL_QuitSubSystem(SDL_INIT_EVENTS);

  puts("PASS Nuvio 07.2 login: official QR layout/actions, expiry keeps frame, "
       "no official-server email button, email focus and Refresh restart");
#else
  // The legacy translation unit is still present and its original path is
  // compiled without any clone-only state.
  assert(login_concluido() == 0 || login_concluido() == 1);
  puts("PASS legacy login smoke (flag off)");
#endif
  return 0;
}
