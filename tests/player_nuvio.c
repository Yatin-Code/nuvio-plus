// 05.1 — opt-in 1.4.9 player opening / buffering / retry metrics.
// Includes player.c so the pure flag helpers are exercised directly; no GL
// window and no network. Compiled with and without NV_TPK_NUVIO_HOME.
#include "../src/player.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NV_TPK_NUVIO_HOME
static void speed_key(SDL_Keycode key) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = key;
  player_evento(&e);
}
#endif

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
  // 05.5: parental guide is the official overlay, not the island card
  // (components-33.css:402-492, helpers-02:441-478, methods-65 schedule).
  assert(NV_NUVIO_PG_LEFT == 64.0f && NV_NUVIO_PG_TOP == 48.0f);
  assert(NV_NUVIO_PG_LINE_W == 6.0f && NV_NUVIO_PG_LINE_R == 2.0f);
  assert(NV_NUVIO_PG_PAD_L == 20.0f && NV_NUVIO_PG_ROW_H == 36.0f &&
         NV_NUVIO_PG_ROW_GAP == 4.0f);
  assert(nuvioPgLineH(0) == 0.0f && nuvioPgLineH(1) == 36.0f);
  assert(nuvioPgLineH(4) == 156.0f && nuvioPgLineH(5) == 196.0f);
  assert(nuvioPgEnterMs(4) == 1820.0f && nuvioPgHideMs(4) == 6820.0f);
  assert(nuvioPgLineExitDelayMs(4) == 940.0f && nuvioPgTotalMs(4) == 8460.0f);
  assert(fabsf(nuvioPgEase(0.0f)) < 0.001f && fabsf(nuvioPgEase(1.0f) - 1.0f) < 0.001f);
  assert(nuvioPgEase(0.5f) > 0.77f && nuvioPgEase(0.5f) < 0.78f);
  assert(nuvioPgItemAlpha(779.0f, 0, 4) == 0.0f);
  assert(nuvioPgItemAlpha(880.0f, 0, 4) > 0.77f && nuvioPgItemAlpha(880.0f, 0, 4) < 0.78f);
  assert(nuvioPgItemAlpha(980.0f, 0, 4) > 0.999f);
  assert(nuvioPgItemAlpha(1619.0f, 3, 4) == 0.0f);
  assert(nuvioPgItemAlpha(6820.0f + 60.0f + 75.0f, 3, 4) > 0.22f &&
         nuvioPgItemAlpha(6820.0f + 60.0f + 75.0f, 3, 4) < 0.23f);
  assert(nuvioPgItemAlpha(6820.0f + 60.0f + 75.0f, 0, 4) == 1.0f);
  assert(nuvioPgLineAt(299.0f, 4) == 0.0f && nuvioPgLineAt(700.0f, 4) == 156.0f);
  assert(nuvioPgLineAt(500.0f, 4) > 120.0f && nuvioPgLineAt(500.0f, 4) < 122.0f);
  assert(nuvioPgLineAt(7760.0f + 150.0f, 4) > 34.0f && nuvioPgLineAt(7760.0f + 150.0f, 4) < 36.0f);
  assert(nuvioPgLineAt(8060.0f, 4) == 0.0f);
  assert(fabsf(nuvioPgContainerAlpha(150.0f, 4) - nuvioPgEase(0.5f)) < 0.001f);
  assert(nuvioPgContainerAlpha(4000.0f, 4) == 1.0f);
  assert(nuvioPgContainerAlpha(8460.0f, 4) == 0.0f);
  // 05.3: control overlay hide timeout (resetControlsAutoHide -> 4200ms) and
  // the 200ms opacity fade. Paused/dialog/seek suppression is the legacy path.
  assert(nuvioEscondeMs() == 4200u);
  assert(NV_NUVIO_ESCONDE_MS == 4200u && NV_NUVIO_CTRL_FADE_MS == 200u);
  // 05.4: match official PLAYER_SPEEDS and initial 1x selection.
  assert(VEL_N == 8);
  assert(VEL_LISTA[0] == 25 && VEL_LISTA[1] == 50 && VEL_LISTA[VEL_N - 1] == 200);
  assert(vel_indice(VEL_NORMAL) == 3);
  assert(vel_passo(100, 1) == 125 && vel_passo(100, -1) == 75);
  assert(VEL_NORMAL == 100);
  // The standalone action preserves platform/live/passthrough guards, opens
  // focused on the current rate, does not preview rates while navigating, and
  // applies only on OK. Back cancels the pending row and restores its source.
  { PlrAcao acoes[PLR_NBTNS]; int n, i, found = 0;
    assert(nuvioSpeedVisivel());
    n = transporteAcoes(acoes);
    for (i = 0; i < n; i++) if (acoes[i].id == PLR_SPEED) found = 1;
    assert(found && transporteHabilitado(PLR_SPEED));
    canalSessao = 1;
    assert(!nuvioSpeedVisivel());
    n = transporteAcoes(acoes); found = 0;
    for (i = 0; i < n; i++) if (acoes[i].id == PLR_SPEED) found = 1;
    assert(!found);
    canalSessao = 0;
  }
  { int i;
    // Speed list top: padding 48 + title 56 + margin 16 (components-34/35);
    // at 143 the last row sub-label clipped in the official comparison.
    assert(fabsf(nuvioSpeedTopo() - 120.0f) < 0.01f);
    aberto = 1; saindo = 0; visivel = 1; barraFoco = skipFoco = 0;
    video_velocidade(VEL_NORMAL); botao = PLR_SPEED;
    assert(ativarBotao(PLR_SPEED, 0));
    assert(speedDialogVisible && speedDialogIndex == 3 && speedDialogSource == PLR_SPEED);
    for (i = 0; i < 9; i++) speed_key(SDLK_UP);
    assert(speedDialogIndex == 0 && video_velocidade_atual() == VEL_NORMAL);
    for (i = 0; i < 9; i++) speed_key(SDLK_DOWN);
    assert(speedDialogIndex == VEL_N - 1);
    speedDialogIndex = vel_indice(VEL_NORMAL);
    speed_key(SDLK_DOWN);
    assert(speedDialogIndex == 4 && video_velocidade_atual() == VEL_NORMAL);
    speed_key(SDLK_ESCAPE);
    assert(!speedDialogVisible && botao == PLR_SPEED && video_velocidade_atual() == VEL_NORMAL);

    assert(ativarBotao(PLR_SPEED, 0));
    assert(speedDialogIndex == 3);
    speed_key(SDLK_DOWN);
    speed_key(SDLK_RETURN);
    assert(speedDialogVisible && video_velocidade_atual() == 125);
    speed_key(SDLK_UP);
    assert(speedDialogIndex == 3 && video_velocidade_atual() == 125);
    speed_key(SDLK_AC_BACK);
    assert(!speedDialogVisible && botao == PLR_SPEED && video_velocidade_atual() == 125);
    assert(ativarBotao(PLR_SPEED, 0));
    assert(speedDialogIndex == 4);
    SDL_Event back; SDL_zero(back);
    back.type = SDL_KEYDOWN;
    back.key.keysym.scancode = NV_SCANCODE_BACK;
    player_evento(&back);
    assert(!speedDialogVisible && botao == PLR_SPEED);
    video_velocidade(VEL_NORMAL);
    aberto = 0;
  }
  // Chapters panel (playerScreenMethods-76): button only with 2+ normalized
  // chapters, focus opens on the current chapter, arrows move focus only,
  // OK seeks and closes, Back cancels restoring the Chapters button.
  { MkvCap caps[4]; PlrAcao acoes[PLR_NBTNS]; int n, i, found;
    MkvCap cru[4] = {{10.0, "B"}, {0.0, "A"}, {10.0, "C"}, {5.0, ""}};
    assert(nuvioCapitulosNormalizar(cru, 4) == 3);
    assert(cru[0].inicio == 0.0 && cru[1].inicio == 5.0 && cru[2].inicio == 10.0);
    assert(!strcmp(cru[2].nome, "B"));
    { MkvCap um[1] = {{0.0, "Solo"}}; assert(nuvioCapitulosNormalizar(um, 1) == 0); }
    { char t1[24], t2[24], t3[24];
      nuvioCapituloTempo(3723.0, t1, sizeof t1); assert(!strcmp(t1, "1:02:03"));
      nuvioCapituloTempo(754.0, t2, sizeof t2); assert(!strcmp(t2, "12:34"));
      nuvioCapituloTempo(7.0, t3, sizeof t3); assert(!strcmp(t3, "0:07")); }
    capmkv_aplicar(NULL, 0);
    n = transporteAcoes(acoes); found = 0;
    for (i = 0; i < n; i++) if (acoes[i].id == PLR_CHAPTERS) found = 1;
    assert(!found);
    caps[0] = (MkvCap){0.0, "Abertura"}; caps[1] = (MkvCap){30.0, "Meio"}; caps[2] = (MkvCap){90.0, ""};
    capmkv_aplicar(caps, 3);
    assert(nuvioCapituloIndice(caps, 3, 45.0) == 1);
    assert(nuvioCapituloPulo(caps, 3, 45.0, 1) == 90.0);
    assert(nuvioCapituloPulo(caps, 3, 90.0, 1) < 0.0);
    assert(nuvioCapituloPulo(caps, 3, 45.0, 0) == 30.0);
    assert(nuvioCapituloPulo(caps, 3, 32.0, 0) == 0.0);
    assert(nuvioCapituloPulo(caps, 3, 1.0, 0) == 0.0);
    n = transporteAcoes(acoes); found = 0;
    for (i = 0; i < n; i++) if (acoes[i].id == PLR_CHAPTERS) found = 1;
    assert(found && transporteHabilitado(PLR_CHAPTERS));
    aberto = 1; saindo = 0; visivel = 1; barraFoco = skipFoco = 0;
    posSeg = 45.0f; botao = PLR_CHAPTERS;
    assert(ativarBotao(PLR_CHAPTERS, 0));
    assert(chaptersPanelVisible && chaptersFocusIndex == 1);
    speed_key(SDLK_DOWN);
    assert(chaptersFocusIndex == 2);
    speed_key(SDLK_UP);
    assert(chaptersFocusIndex == 1);
    speed_key(SDLK_ESCAPE);
    assert(!chaptersPanelVisible && botao == PLR_CHAPTERS);
    assert(ativarBotao(PLR_CHAPTERS, 0));
    speed_key(SDLK_DOWN);
    speed_key(SDLK_RETURN);
    assert(!chaptersPanelVisible && posSeg == 90.0f);
    // Seek-bar chapter marks + current-chapter title (methods-76:58-105,
    // components-35:552-602): interior fractions only, the official % left
    // rounding (2dp of percent), trimmed title with the panel's fallback,
    // and the CSS metrics min(0.104vw,4px) / min(0.417vw,8px) at 1920.
    assert(fabsf(nuvioCapituloMarcaFrac(30.0, 120.0) - 0.25f) < 0.001f);
    assert(fabsf(nuvioCapituloMarcaFrac(90.0, 120.0) - 0.75f) < 0.001f);
    assert(fabsf(nuvioCapituloMarcaFrac(40.0, 120.0) - 0.3333f) < 0.0001f);
    assert(nuvioCapituloMarcaFrac(0.0, 120.0) < 0.0f);
    assert(nuvioCapituloMarcaFrac(120.0, 120.0) < 0.0f);
    assert(nuvioCapituloMarcaFrac(150.0, 120.0) < 0.0f);
    assert(nuvioCapituloMarcaFrac(30.0, 0.0) < 0.0f);
    assert(fabsf(nuvioCapituloMarcaW(1920.0f) - 1.9968f) < 0.001f);
    assert(fabsf(nuvioCapituloMarcaW(3840.0f) - 3.9936f) < 0.001f);
    assert(nuvioCapituloMarcaW(7680.0f) == 4.0f);
    assert(nuvioCapituloMarcaW(0.0f) == 0.0f);
    assert(fabsf(nuvioCapituloTituloGap(1920.0f) - 8.0f) < 0.001f);
    assert(nuvioCapituloTituloGap(960.0f) > 4.0f && nuvioCapituloTituloGap(960.0f) < 4.01f);
    { char rot[96], espRot[96];
      nuvioCapituloTitulo(caps, 3, 45.0, rot, sizeof rot); assert(!strcmp(rot, "Meio"));
      snprintf(espRot, sizeof espRot, i18n("Capítulo %d"), 3);
      nuvioCapituloTitulo(caps, 3, 95.0, rot, sizeof rot); assert(!strcmp(rot, espRot));
      nuvioCapituloTitulo(caps, 3, 0.0, rot, sizeof rot); assert(!strcmp(rot, "Abertura"));
      nuvioCapituloTitulo(caps, 1, 0.0, rot, sizeof rot); assert(!strcmp(rot, ""));
      nuvioCapituloTitulo(NULL, 0, 0.0, rot, sizeof rot); assert(!strcmp(rot, ""));
      { MkvCap esp[3] = {{0.0, "  Intro  "}, {10.0, "   "}, {20.0, "Fim"}};
        nuvioCapituloTitulo(esp, 3, 1.0, rot, sizeof rot); assert(!strcmp(rot, "Intro"));
        snprintf(espRot, sizeof espRot, i18n("Capítulo %d"), 2);
        nuvioCapituloTitulo(esp, 3, 15.0, rot, sizeof rot); assert(!strcmp(rot, espRot)); } }
    // Media-key chapter skip (official MediaTrackNext/Previous 176/177,
    // resolveMediaAction -> skipPlayerChapter): PgDn/PgUp and SDL
    // AUDIONEXT/AUDIOPREV jump between chapters in VOD; held-key repeat and
    // end-of-list do not jump.
    posSeg = 45.0f; assert(nuvioPularCapitulo(1)); assert(posSeg == 90.0f);
    posSeg = 45.0f; speed_key(SDLK_PAGEDOWN); assert(posSeg == 90.0f);
    posSeg = 45.0f; speed_key(SDLK_AUDIONEXT); assert(posSeg == 90.0f);
    posSeg = 45.0f; assert(nuvioPularCapitulo(0)); assert(posSeg == 30.0f);
    posSeg = 45.0f; speed_key(SDLK_PAGEUP); assert(posSeg == 30.0f);
    posSeg = 32.0f; speed_key(SDLK_AUDIOPREV); assert(posSeg == 0.0f);
    posSeg = 90.0f; assert(!nuvioPularCapitulo(1)); assert(posSeg == 90.0f);
    { SDL_Event rep; SDL_zero(rep);
      rep.type = SDL_KEYDOWN; rep.key.repeat = 1;
      rep.key.keysym.sym = SDLK_PAGEDOWN;
      posSeg = 45.0f; player_evento(&rep); assert(posSeg == 45.0f); }
    capmkv_aplicar(NULL, 0);
    aberto = 0;
  }
  puts("PASS player 1.4.9: shell, pause/seek metrics, 4200ms controls, speed list/picker/focus/Back/apply, chapters panel, seek-bar marks/title");
#else
  // Flag-off smoke: the legacy helpers are not present; the production file
  // still compiles and the opening state machine starts clean.
  assert(!player_fonte_falhou());
  assert(VEL_N == 6 && vel_indice(VEL_NORMAL) == 1);
  assert(VEL_LISTA[0] == 75 && VEL_LISTA[VEL_N - 1] == 200);
  puts("PASS legacy player smoke (flag off)");
#endif
  return 0;
}
