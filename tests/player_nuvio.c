// 05.1 — opt-in 1.4.9 player opening / buffering / retry metrics.
// Includes player.c so the pure flag helpers are exercised directly; no GL
// window and no network. Compiled with and without NV_TPK_NUVIO_HOME.
#include "../src/player.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  // Official components-30.css: 0.28 top / 0.58 at 58% / 0.92 bottom.
  assert(fabsf(nuvioScrim(0.0f) - 0.28f) < 0.001f);
  assert(fabsf(nuvioScrim(NV_NUVIO_PLR_SCRIM_AT) - 0.58f) < 0.001f);
  assert(fabsf(nuvioScrim(1.0f) - 0.92f) < 0.001f);
  assert(nuvioScrim(0.29f) > 0.28f && nuvioScrim(0.29f) < 0.58f);
  assert(nuvioScrim(0.8f) > 0.58f && nuvioScrim(0.8f) < 0.92f);
  // Identity: 640x230 stack, 420x170 logo cap, 42px title, 24-30 subtitle,
  // 18-24 status, 96x96 ring.
  assert(NV_NUVIO_PLR_STACK_W == 640.0f && NV_NUVIO_PLR_STACK_H == 230.0f);
  assert(NV_NUVIO_PLR_LOGO_W == 420.0f && NV_NUVIO_PLR_LOGO_H == 170.0f);
  assert(NV_NUVIO_PLR_TITLE_PX == 42.0f);
  assert(NV_NUVIO_PLR_SUB_MIN == 24.0f && NV_NUVIO_PLR_SUB_MAX == 30.0f);
  assert(NV_NUVIO_PLR_STATUS_MIN == 18.0f && NV_NUVIO_PLR_STATUS_MAX == 24.0f);
  assert(NV_NUVIO_PLR_RING == 96.0f);
  // Official buffering indicator: no stall delay and opacity 180ms ease.
  // 0 -> 1 over the transition, then back to 0, without a jump.
  assert(fabsf(nuvioBufferEase(0.0f)) < 0.001f);
  assert(fabsf(nuvioBufferEase(1.0f) - 1.0f) < 0.001f);
  assert(nuvioBufferEase(0.5f) > 0.78f && nuvioBufferEase(0.5f) < 0.82f);
  assert(!nuvioBufferVisivel(1000, 1));
  assert(nuvioBufferVisivel(1090, 1) && nuvioBufferAlfa > 0.78f);
  assert(nuvioBufferVisivel(1180, 1) && fabsf(nuvioBufferAlfa - 1.0f) < 0.001f);
  assert(nuvioBufferVisivel(1181, 0) && nuvioBufferAlfa > 0.99f);
  assert(nuvioBufferVisivel(1271, 0) && nuvioBufferAlfa > 0.18f && nuvioBufferAlfa < 0.22f);
  assert(!nuvioBufferVisivel(1361, 0) && nuvioBufferAlfa < 0.001f);
  // Error shell: 0.94 veil, one 220x56 radius-14 Go Back button.
  assert(fabsf(NV_NUVIO_PLR_ERRO_VEIL - 0.94f) < 0.001f);
  assert(NV_NUVIO_PLR_BTN_W == 220.0f && NV_NUVIO_PLR_BTN_H == 56.0f);
  assert(NV_NUVIO_PLR_BTN_R == 14.0f);
  { GfxRect b = nuvioErroBotao(0), bd = nuvioErroBotao(1);
    assert(b.w == 220.0f && b.h == 56.0f);
    assert(fabsf(b.x - (NV_TELA_W - 220.0f) * 0.5f) < 0.01f);
    // The button is the LAST item of one centered column, not pinned at 0.72H.
    assert(fabsf(b.y - nuvioErroButtonY(0)) < 0.01f);
    assert(fabsf(bd.y - nuvioErroButtonY(1)) < 0.01f);
    assert(b.y > NV_TELA_H * 0.50f && b.y < NV_TELA_H * 0.60f);
    assert(bd.y > b.y); }   // details add a line, so the whole shell grows
  // Both error exits go to the source sheet (official navigateBackToStream).
  { int p = 0, e = 1;
    nuvioErroVoltarFontes(&p, &e);
    assert(p == 1 && e == 0); }
  { int p0, e0;
    player_shot_erro_fonte("Fonte sem vídeo", "Abra Fontes e tente outra.");
    assert(player_fonte_falhou());
    erroEscolher(0); p0 = player_pediu_fontes(); e0 = player_fonte_falhou();
    assert(p0 == 1 && e0 == 0);
    player_shot_erro_fonte("Fonte sem vídeo", "Abra Fontes e tente outra.");
    erroEscolher(1); p0 = player_pediu_fontes(); e0 = player_fonte_falhou();
    assert(p0 == 1 && e0 == 0); }
  // 05.2: control gradients and seek geometry (components-30/31.css).
  assert(NV_NUVIO_CTRL_TOP_H == 150.0f && fabsf(NV_NUVIO_CTRL_TOP_A - 0.70f) < 0.001f);
  assert(NV_NUVIO_CTRL_BOT_H == 200.0f && fabsf(NV_NUVIO_CTRL_BOT_A - 0.80f) < 0.001f);
  assert(nuvioCtrlTopH() == 150.0f && nuvioCtrlBotH() == 200.0f);
  assert(NV_NUVIO_PROGRESS_H == 6.0f && NV_NUVIO_PROGRESS_FOCUS == 10.0f);
  assert(nuvioSeekH() == 8.0f);
  assert(NV_NUVIO_PAUSE_INSET == 40.0f);
  { GfxRect p = nuvioPauseRect(200.0f, 60.0f);
    assert(p.x == NV_TELA_W - 40.0f - 200.0f);
    assert(p.y == NV_TELA_H - 40.0f - 60.0f); }
  // 05.3: control overlay hide timeout (resetControlsAutoHide -> 4200ms) and
  // the 200ms opacity fade. Paused/dialog/seek suppression is the legacy path.
  assert(nuvioEscondeMs() == 4200u);
  assert(NV_NUVIO_ESCONDE_MS == 4200u && NV_NUVIO_CTRL_FADE_MS == 200u);
  // 05.4: panels. The in-player panels are owned by faixas.c; src/player.c
  // only opens them via pedFaixas, so only the existing state is asserted.
  // Official PLAYER_SPEEDS is [0.25..2] (8 values); native VEL_LISTA is
  // [0.75..2] (6) — reported as a gap, not changed here (out of scope).
  assert(VEL_N == 6);
  assert(VEL_LISTA[0] == 75 && VEL_LISTA[VEL_N - 1] == 200);
  assert(vel_passo(100, 1) == 125 && vel_passo(100, -1) == 75);
  assert(VEL_NORMAL == 100);
  puts("PASS player 1.4.9: scrim, identity, 96 ring, error shell, Go Back exits, pause/seek metrics, 4200ms control timeout, panel state");
#else
  // Flag-off smoke: the legacy helpers are not present; the production file
  // still compiles and the opening state machine starts clean.
  assert(!player_fonte_falhou());
  puts("PASS legacy player smoke (flag off)");
#endif
  return 0;
}
