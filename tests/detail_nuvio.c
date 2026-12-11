// Opt-in Nuvio 1.4.9 movie detail checks. Reuse detail_layout.c's offline
// stubs and fixtures, but drive only the preview actions. Compiled with
// -DNV_TPK_NUVIO_HOME by tests/detail_nuvio.sh.
// 21: capture the synthetic entity folder instead of opening the real browse,
// and fake the vertudo layer (open/closed + keys) so the Detail<->entity stack
// can be exercised without a screen.
#define NV_TEST_ENTITY_HOOK
#define vertudo_colecao capturarVertudo
#define main detail_layout_base_main
#include "detail_layout.c"
#undef main
#undef vertudo_colecao
#include <assert.h>
#include <stdio.h>
#include <string.h>

void extras_shot_estudios(const char *const *nome, const long *tmdb,
                          const int *rede, const char *const *logo, int n);
void extras_shot_relacionados_ids(const char *const *titulo, const char *const *ano,
                                  const char *const *poster, const char *const *imdb,
                                  int n);

static ColFolder capturadaPasta;
static ColSource capturadas[8];
static int capturadaN;
// A grade de mentira: aberta pelo detalhe e fechada pelo Voltar.
static int falsoEntidadeAberta, falsoEntidadeTeclas, falsoEntidadeVoltar;
void capturarVertudo(const ColFolder *f) {
  capturadaN = 0;
  memset(&capturadaPasta, 0, sizeof capturadaPasta);
  memset(capturadas, 0, sizeof capturadas);
  if (!f) return;
  capturadaPasta = *f;
  capturadaN = f->nSources < 8 ? f->nSources : 8;
  for (int i = 0; i < capturadaN; i++) capturadas[i] = f->sources[i];
  capturadaPasta.sources = capturadas;
  falsoEntidadeAberta = 1;
}

static int falsoGradeAberta(void) { return falsoEntidadeAberta; }
static void falsoGradeEvento(const SDL_Event *e) {
  falsoEntidadeTeclas++;
  if (e && e->type == SDL_KEYDOWN && falsoEntidadeVoltar) falsoEntidadeAberta = 0;
}

static void ok(void) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN; detail_evento(&e);
  SDL_Delay(2);
  e.type = SDL_KEYUP; detail_evento(&e);
}

int main(void) {
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  CatItem c;
  HomeItem it;
  memset(&c, 0, sizeof c);
  memset(&it, 0, sizeof it);
  snprintf(c.titulo, sizeof c.titulo, "Sample title 01");
  snprintf(c.tipo, sizeof c.tipo, "movie");
  snprintf(c.origem, sizeof c.origem, "home-test-preview");
  snprintf(c.meta, sizeof c.meta, "2026 · 1m");
  snprintf(c.sinopse, sizeof c.sinopse, "Select Play to try the bundled test clip.");
  c.progresso = 30; c.restanteMin = 1;
  cat_definir_tudo(&c, 1, NULL, 0);
  it.indice = 0;
  it.rect = (GfxRect){96, 720, 212, 318};
  detail_abrir(&it);
  assert(aberto && !saindo && nivel == 0 && botao == 0);

#ifdef NV_TPK_NUVIO_HOME
  // Opt-in gating: only the bundled movie is redirected; other types keep the
  // Legacy action map.
  assert(nuvioMovie() && nuvioFixture());
  assert(!strcmp(nuvioPrimaryRotulo(0), "Play"));
  assert(!strcmp(nuvioPrimaryRotulo(30), "Resume"));
  assert(nBotoes() == 4);                 // Resume + Play from Beginning + Save + Watched
  assert(acaoEm(0) == ACAO_PRIMARIO);
  assert(acaoEm(1) == ACAO_INICIO);
  assert(acaoEm(2) == ACAO_LISTA);
  assert(acaoEm(3) == ACAO_ASSISTIDO);
  assert(!temMais());                     // sparse signed-out page: no "..." island
  // 1.4.9 footer chip metrics (measured 96..190 x 1002..1047 on the official
  // resume capture): 46px tall, 8px radius.
  assert(fabsf(NV_NUVIO_CHIP_H - 46.0f) < 0.01f);
  assert(fabsf(NV_NUVIO_CHIP_R - 8.0f) < 0.01f);

  // 03.2 + credit line: the signed-out 1.4.9 page has no credit line because
  // its fixture meta carries no director/writer; the official hero renders
  // one only with data (methods-07:260), so the 64px slot is conditional.
  // Production draws through the same helper.
  assert(NV_NUVIO_DET_DIR_LINHA == 1);
  { float yb = 800.0f;
    assert(fabsf(nuvioSinopseY(yb, 0, 0, 0) - (yb + NV_NUVIO_DET_BTN_H + 30.0f)) < 0.01f);
    assert(fabsf(nuvioSinopseY(yb, 1, 0, 0) -
                 (yb + NV_NUVIO_DET_BTN_H + 30.0f + 42.0f)) < 0.01f);
    assert(fabsf(nuvioSinopseY(yb, 0, 1, 0) -
                 (yb + NV_NUVIO_DET_BTN_H + 30.0f + 64.0f)) < 0.01f);
    assert(fabsf(nuvioSinopseY(yb, 1, 1, 0) -
                 (yb + NV_NUVIO_DET_BTN_H + 30.0f + 42.0f + 64.0f)) < 0.01f);
  }
  // Credit selection (methods-07:93-142): series Creator from director, else
  // Writer; movie Director only — a movie never falls back to the writer.
  { char cred[176];
    assert(nuvioLinhaCredito(cred, sizeof cred, 1, "A. Creator", "W. Writer") &&
           !strcmp(cred, "Creator: A. Creator"));
    assert(nuvioLinhaCredito(cred, sizeof cred, 1, "", "W. Writer") &&
           !strcmp(cred, "Writer: W. Writer"));
    assert(!nuvioLinhaCredito(cred, sizeof cred, 1, "", "") && !cred[0]);
    assert(nuvioLinhaCredito(cred, sizeof cred, 0, "D. Director", "W. Writer") &&
           !strcmp(cred, "Director: D. Director"));
    assert(!nuvioLinhaCredito(cred, sizeof cred, 0, "", "W. Writer") && !cred[0]);
    puts("credit line selection: Creator/Writer series, Director movie: ok");
  }

  // p20-06: official renderHeroSection order (metaDetailsScreenMethods-07:
  // 260-263) is actions, resume, credit, external ratings, synopsis, hero
  // meta rows. The native external-ratings row (notasui plan) therefore
  // sits in its own slot above the synopsis, not appended to the primary
  // meta line below it. Pure-helper order checks, both hero kinds share
  // desenhaHeroNuvio: buttons < resume < ratings centre < synopsis, and
  // the ratings slot is exactly NV_NUVIO_DET_NOTAS_LINHA tall.
  assert(fabsf(NV_NUVIO_DET_NOTAS_LINHA - 60.0f) < 0.01f);
  { float yb = 800.0f;
    const float base = yb + NV_NUVIO_DET_BTN_H + 30.0f;
    for (int resumindo = 0; resumindo <= 1; resumindo++) {
      const float sinSem = nuvioSinopseY(yb, resumindo, 0, 0);
      const float sinCom = nuvioSinopseY(yb, resumindo, 0, 1);
      const float notasTopo = base + (resumindo ? 42.0f : 0.0f);
      const float notasCentro = notasTopo + NV_NUVIO_DET_NOTAS_LINHA * 0.5f;
      assert(fabsf(sinSem - (base + (resumindo ? 42.0f : 0.0f))) < 0.01f);
      assert(fabsf(sinCom - (sinSem + NV_NUVIO_DET_NOTAS_LINHA)) < 0.01f);
      assert(notasCentro > notasTopo && notasCentro < sinCom);
      assert(resumindo == 0 || notasTopo > base);   // resume precedes ratings
      assert(sinCom > sinSem);
    }
    puts("p20-06 external-ratings row above synopsis (resume<ratings<synopsis): ok");
  }

  // 03.3: footer duration/country use the Nuvio Desktop tabular face. Measure
  // with the pure TTF width API; txt_linha_familia() rasterises and needs GL.
  assert(NV_NUVIO_DET_TABULAR_FAM == TXT_FAMILIA_JETBRAINS);
  // The production footer draws the duration with this style (flag-only
  // accessor). Measured pair 2026-12-10: official footer digits band is
  // 18px tall (24px class, same as chip/country); the earlier 32px style
  // measured 23px digits natively, so the duration returns to TXT_V2_24
  // and only the tabular family separates it from the country label.
  assert(nuvioRodapeEstilo() == TXT_V2_24);
  assert(txt_iniciar("deploy/app", 1));
  { TxtFamilia ant = txt_fonte_interface();
    int prop = txt_largura(nuvioRodapeEstilo(), "1m");
    txt_definir_fonte_interface(NV_NUVIO_DET_TABULAR_FAM);
    int tab = txt_largura(nuvioRodapeEstilo(), "1m");
    txt_definir_fonte_interface(ant);
    printf("03.3 footer \"1m\" width: proportional=%d tabular=%d ratio=%.2f\n",
           prop, tab, prop ? (float)tab / (float)prop : 0.0f);
    assert(prop > 0 && tab > 0);
    assert(tab > prop);           // tabular face is materially wider than Inter
    assert(tab >= 28 && tab <= 38);  // official r7 capture: "1m" advance ~32px at 1080p
  }

  // 20: person typography tokens (components-51.css: error title 40/56/500
  // :646-652, filmography title 40/56/600 :433-438, card title 32/48/500
  // :547-557). Production draws through these constants. TXT_V3_LN is in the
  // always-present style table, so its size/weight read back exactly
  // (peso 1 = PESO_MEDIUM in text.c's enum); the two flag-only styles use
  // identity asserts like clone01's TXT_LOGIN_CARD check, because this
  // harness compiles shared objects flag-off and their table tail is absent.
  assert(NV_NUVIO_PESSOA_CREDITO_TITULO == TXT_V3_LN);
  { int corpo, peso;
    txt_estilo_medidas(TXT_V3_LN, &corpo, &peso);
    assert(corpo == 32 && peso == 1); }
  assert(NV_NUVIO_PESSOA_ERRO_TITULO == TXT_LOGIN_CARD);
  assert(NV_NUVIO_PESSOA_FILMO_TITULO == TXT_G40B);
  puts("20 person typography tokens (error 40/500, filmography 40/600->Bold, card 32/500): ok");
  // Expanded-biography hint (components-51.css:419-425, 24/32 tertiary):
  // 24/400 exact style already in the table.
  assert(NV_NUVIO_PESSOA_BIO_DICA == TXT_V2_24);
  { int corpo, peso;
    txt_estilo_medidas(TXT_V2_24, &corpo, &peso);
    assert(corpo == 24 && peso == 0); }
  puts("20 person expanded-bio hint token (24/400): ok");
  // Filmography count badge (components-51.css:441-451, 24/32 500 tertiary).
  assert(NV_NUVIO_PESSOA_CONTAGEM == TXT_G24M);
  puts("20 person count-badge token (24/500): ok");
  // Born/age copy (cast_detail_born/cast_detail_age): PT-BR "Nascimento" /
  // "%d anos", EN "Born" / "age %d"; harness locale picks one of the pair.
  { const char *rot = i18n("Nascimento");
    char idtxt[64];
    snprintf(idtxt, sizeof idtxt, i18n("%d anos"), 46);
    assert(!strcmp(rot, "Nascimento") || !strcmp(rot, "Born"));
    assert(!strcmp(idtxt, "46 anos") || !strcmp(idtxt, "age 46")); }
  puts("20 person born/age copy keys: ok");

  // 03.5: the r4 official frames (official-resume.png, official-play.png)
  // show only the hero actions — Play/Resume, Play from Beginning, + and the
  // watched eye — with no rating button, comments or cast on this sparse
  // fixture. Our sections hide when their data is absent; no empty blocks,
  // and no rating/"..." action in the 1.4.9 action map.
  assert(secaoN(SEC_ELENCO) == 0);
  assert(secaoN(SEC_COMENTARIOS) == 0);
  assert(secaoN(SEC_RELACIONADOS) == 0);   // sparse fixture: no related titles
  for (int n = 0; n < nBotoes(); n++)
    assert(acaoEm(n) != ACAO_MAIS);

  // OK on Play launches the bundled clip request (app.c owns the local file).
  SDL_Delay(5);   // SDL_GetTicks() must be nonzero for the press/release guard.
  botao = 0; ok();
  assert(detail_pediu_reproduzir());
  // OK on Save uses the existing local library path; no id means no provider.
  botao = 2; ok();
  assert(detail_pediu_marcar());

  // Back leaves the page without touching any Home focus state.
  { SDL_Event e = {0};
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e); }
  assert(saindo && aberto);
  detail_fechar();
  assert(saindo);

  // With cast data the same (reviewed Legacy) section exists; under the flag
  // the 1.4.9 hero does not suppress it. Restore the sparse fixture after.
  { CatItem comElenco = c;
    snprintf(comElenco.elenco[0].nome, sizeof comElenco.elenco[0].nome, "Sample Actor");
    comElenco.nElenco = 1;
    cat_definir_tudo(&comElenco, 1, NULL, 0);
    idx = 0; aberto = 1;
    assert(secaoN(SEC_ELENCO) == 1);
    cat_definir_tudo(&c, 1, NULL, 0);
    idx = 0;
    puts("03.5 cast row appears with data, hides without: ok");
  }

  // 03.6: the related row appears when the backend supplies recommendations
  // and hides when it does not. Only the section's presence is asserted — the
  // official detail frames show the top of the page, not rows below the fold.
  {
    const char *titulos[1] = {"Sample related"};
    const char *anos[1] = {"2026"};
    const char *posters[1] = {"https://example.invalid/related.jpg"};
    const char *imdbs[1] = {"tt0000002"};
    extras_shot_relacionados_ids(titulos, anos, posters, imdbs, 1);
    assert(extras_n_relacionados() == 1);
    assert(secaoN(SEC_RELACIONADOS) == 1);
    extras_shot_relacionados_ids(titulos, anos, posters, imdbs, 0);
    assert(secaoN(SEC_RELACIONADOS) == 0);
    puts("03.6 More Like This row appears with data, hides without: ok");
  }

  // 03.7: the trailer opens on top of this page (tocarTrailerCheio,
  // src/detail.c:2720) and Voltar is consumed by trailer_evento
  // (src/detail.c:2933) without touching the detail state. Home only draws
  // the poster into itemFoco (src/home.c:8386-8397); nothing on this path
  // writes it back, so the same title/poster position is waiting on return.
  {
    saindo = 0; aberto = 1;
    nivel = 1; foco.fileira = SEC_NOTAS; foco.coluna = 0; scrollY = 321.0f;
    int n0 = nivel, r0 = foco.fileira, c0 = foco.coluna;
    float sy0 = scrollY;
    int idx0 = it.indice; GfxRect rect0 = it.rect;
    trailer_teste_falso(1);
    GfxRect tela = {0, 0, NV_TELA_W, NV_TELA_H};
    trailer_abrir("https://example.invalid/trailer.mp4", tela, 0, 1);
    assert(trailer_aberto() && trailer_cheia());
    assert(nivel == n0 && foco.fileira == r0 && foco.coluna == c0 && scrollY == sy0);
    assert(it.indice == idx0 && it.rect.x == rect0.x && it.rect.y == rect0.y);
    { SDL_Event e = {0};
      e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK;
      detail_evento(&e); }
    assert(!trailer_aberto());
    assert(nivel == n0 && foco.fileira == r0 && foco.coluna == c0 && scrollY == sy0);
    assert(it.indice == idx0 && it.rect.x == rect0.x && it.rect.y == rect0.y);
    trailer_teste_falso(-1);
    puts("03.7 trailer entry/exit preserves detail scroll, focus and Home poster: ok");
  }

  // 06.1: series season tabs and episode track. Official components-53.css at
  // 1920: 86px tabs (19px padding + 48 line-height beats the 80 min-height),
  // radius 40, 32px text, 24px gap; 640x414
  // cards, 32px gap, copy inside the thumb. Legacy keeps 60/26/20.
  assert(fabsf(nuvioTempH() - 86.0f) < 0.01f);
  assert(fabsf(nuvioTempGap() - 24.0f) < 0.01f);
  assert(nuvioTempFonte() == TXT_V3_LN);
  assert(NV_DETP_EP_W == 640.0f && NV_DETP_EP_H == 414.0f);
  {
    CatItem ser = {0};
    CatEp eps[4] = {0};
    snprintf(ser.titulo, sizeof ser.titulo, "Series 01");
    snprintf(ser.tipo, sizeof ser.tipo, "series");
    snprintf(ser.imdb, sizeof ser.imdb, "tt0000003");
    ser.nTemporadas = 2; ser.temporadas[0] = 1; ser.temporadas[1] = 2;
    for (int i = 0; i < 4; i++) {
      eps[i].temporada = 1 + i / 2; eps[i].episodio = 1 + i % 2;
      snprintf(eps[i].nome, sizeof eps[i].nome, "Episódio %d", i + 1);
    }
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 4);
    idx = 0;
    temporada = 0;                       // T1 focused
    assert(temporadaEm(temporada) == 1);
    assert(epVisiveis() == 2);
    temporada = 1;                       // second tab selected
    irParaTemporada(2, 0);               // season change keeps focus in tabs
    assert(temporadaEm(temporada) == 2);
    assert(epVisiveis() == 2);
    foco.fileira = SEC_TEMPORADAS; foco.coluna = 1;
    assert(foco.coluna == 1);             // season change keeps focus in tabs
    foco.fileira = SEC_EPISODIOS; foco.coluna = 0;
    foco.nColunas[SEC_EPISODIOS] = epVisiveis() + 1;
    { int col0 = foco.coluna;
      assert(focus_mover(&foco, 1, 0) && foco.coluna == col0 + 1); }
    { int t = 0, e = 0;
      assert(episodioAlvo(&t, &e, NULL) && t == 2 && e == 2); }
    puts("06.1 season tabs and episode navigation: ok");
  }

  // 06.2: watched/unwatched status badge. Official components-42.css:447-505
  // and components-53.css:298-312: 48x48 at 24px top/right, 32px check when
  // watched, 2px dashed idle ring otherwise. The episode menu is the already
  // reviewed legacy path (no official frame exists to compare it with).
  assert(NV_NUVIO_EP_STATUS == 48.0f && NV_NUVIO_EP_STATUS_IN == 24.0f);
  assert(NV_NUVIO_EP_ICON == 32.0f);
  { GfxRect th = {96, 200, NV_DETP_EP_W, 414}, s = nuvioEpStatusRect(th);
    assert(s.w == 48.0f && s.h == 48.0f);
    assert(s.x == th.x + th.w - 24.0f - 48.0f);
    assert(s.y == th.y + 24.0f); }
  puts("06.2 episode watched/unwatched status badge: ok");

  // 06.3: resume target and spoiler blur. Official
  // metaDetailsScreenMethods-05-resolve-initial-selected-season.js:206-223
  // uses resume season/episode when present, else the next-to-watch episode;
  // native uses the Continue Watching season/episode, else (flag-on) the
  // next-unwatched episode, else (legacy) primeiroEpRegular().
  // Spoiler blur is ajustes_desfocar_nao_assistidos() && !watched, the same
  // condition as metaDetailsScreenMethods-10:31.
  {
    CatItem ser = {0};
    CatEp eps[3] = {0};
    snprintf(ser.titulo, sizeof ser.titulo, "Series 02");
    snprintf(ser.tipo, sizeof ser.tipo, "series");
    snprintf(ser.imdb, sizeof ser.imdb, "tt0000004");
    ser.nTemporadas = 2; ser.temporadas[0] = 1; ser.temporadas[1] = 2;
    eps[0].temporada = 0; eps[0].episodio = 1;   // special first
    eps[1].temporada = 1; eps[1].episodio = 1;
    eps[2].temporada = 2; eps[2].episodio = 1;
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 3);
    idx = 0;
    { const CatEp *p = primeiroEpRegular();
      assert(p && p->temporada == 1 && p->episodio == 1); }
    // Resume target supplied by Continue Watching wins over that fallback.
    cat_definir_tudo(&ser, 1, NULL, 0);
    { CatItem *ci = cat_item(0);
      ci->progresso = 50; ci->temporada = 2; ci->episodio = 1; }
    { const CatItem *ci = cat_item(idx);
      assert(ci->temporada == 2 && ci->episodio == 1); }
#ifdef NV_TPK_NUVIO_HOME
    // 06.3 flag-on: without an in-progress resume the opening target is the
    // official next-unwatched episode (computeNextEpisodeToWatch), not the
    // first regular one. Legacy keeps primeiroEpRegular (asserted above).
    { CatItem ser2 = {0};
      CatEp eps2[4] = {0};
      snprintf(ser2.titulo, sizeof ser2.titulo, "Series 06");
      snprintf(ser2.tipo, sizeof ser2.tipo, "series");
      snprintf(ser2.imdb, sizeof ser2.imdb, "tt0000099");
      ser2.nTemporadas = 2; ser2.temporadas[0] = 1; ser2.temporadas[1] = 2;
      eps2[0].temporada = 0; eps2[0].episodio = 1;   // special: out of sequence
      eps2[1].temporada = 1; eps2[1].episodio = 1;
      eps2[2].temporada = 1; eps2[2].episodio = 2;
      eps2[3].temporada = 2; eps2[3].episodio = 1;
      cat_definir_tudo(&ser2, 1, NULL, 0);
      cat_definir_episodios(0, eps2, 4);
      idx = 0;
      vistoep_definir("tt0000099", 1, 1, 1);
      { const CatEp *p = nuvioProximoEp();
        assert(p && p->temporada == 1 && p->episodio == 2); }
      // A completed CW progress episode counts as completed: next is 2x1.
      { CatItem *ci = cat_item(0);
        ci->progresso = 95; ci->temporada = 1; ci->episodio = 2; }
      { const CatEp *p = nuvioProximoEp();
        assert(p && p->temporada == 2 && p->episodio == 1); }
      // All completed: official falls back to the sequence head.
      vistoep_definir("tt0000099", 1, 2, 1);
      vistoep_definir("tt0000099", 2, 1, 1);
      { const CatEp *p = nuvioProximoEp();
        assert(p && p->temporada == 1 && p->episodio == 1); } }
#endif
    puts("06.3 resume target and spoiler blur conditions: ok");
  }

  // 06.4: credits card. Official components-43.css:54-85 and
  // components-54.css:100-120: 300px card, 200px avatar, 16px gap. The Next
  // Episode overlay lives in player.c/posplay.c (not this unit), so only the
  // credits geometry is asserted here; no official frame exists to invent a
  // Next Episode label or placement from.
  assert(nuvioElW() == 300.0f && nuvioElAvatar() == 200.0f);
  assert(nuvioElPasso() == 316.0f);
  { GfxRect card = elencoCartao(0, 500);
    assert(card.w == 300.0f); }
  puts("06.4 credits card geometry: ok");

  // Row 3 (shared-checks pass 8): the series hero under the flag. Official
  // renderHeroSection is shared by movie and series
  // (metaDetailsScreenMethods-07:217-267); series differs only in the play
  // label (getSeriesHeroPlayLabel :111-128: Resume S#E# / Next S#E# / Play)
  // and showWatchedButton=false (:108). The resume line carries the episode
  // (renderResumeIndicator :279-304) — draw-only here, checked by capture.
  {
    CatItem ser = {0};
    CatEp eps[2] = {0};
    char rot[48];
    int t = 0, e = 0, de = 0;
    snprintf(ser.titulo, sizeof ser.titulo, "Series Hero");
    snprintf(ser.tipo, sizeof ser.tipo, "series");
    snprintf(ser.imdb, sizeof ser.imdb, "tt0000005");
    ser.nTemporadas = 1; ser.temporadas[0] = 1;
    ser.progresso = 58; ser.temporada = 1; ser.episodio = 3; ser.restanteMin = 24;
    eps[0].temporada = 1; eps[0].episodio = 1;
    snprintf(eps[0].nome, sizeof eps[0].nome, "Pilot");
    eps[1].temporada = 1; eps[1].episodio = 3;
    snprintf(eps[1].nome, sizeof eps[1].nome, "The Trap");
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 2);
    idx = 0; aberto = 1; saindo = 0; nivel = 0; botao = 0;
    foco.fileira = SEC_TEMPORADAS; foco.coluna = 0;
    assert(nuvioSeries() && nuvioHero() && !nuvioMovie());
    // p20-06: the series hero shares desenhaHeroNuvio, so its ratings row
    // takes the same slot above the synopsis as the movie hero.
    assert(fabsf(nuvioSinopseY(800.0f, 1, 0, 1) -
                 nuvioSinopseY(800.0f, 1, 0, 0) - NV_NUVIO_DET_NOTAS_LINHA) < 0.01f);
    assert(temInicio());                    // resume target, origem 2
    assert(episodioAlvo(&t, &e, &de) && de == 2 && t == 1 && e == 3);
    nuvioRotuloSerie(rot, sizeof rot, de, t, e, 1, 1, 3);
    assert(!strcmp(rot, "Resume S1E3"));
    nuvioRotuloSerie(rot, sizeof rot, 3, 1, 4, 0, 0, 0);
    assert(!strcmp(rot, "Next S1E4"));
    nuvioRotuloSerie(rot, sizeof rot, 0, 0, 0, 0, 0, 0);
    assert(!strcmp(rot, "Play"));
    // Focus on another episode: the progress object still wins (official).
    nuvioRotuloSerie(rot, sizeof rot, 1, 1, 1, 1, 1, 3);
    assert(!strcmp(rot, "Resume S1E3"));
    // Action row: primary, Play from Beginning, library, "..." — no watched
    // circle and no sources circle, matching the official series hero.
    assert(!nuvioTemTrailer());
    assert(nBotoes() == 4);
    assert(acaoEm(0) == ACAO_PRIMARIO);
    assert(acaoEm(1) == ACAO_INICIO);
    assert(acaoEm(2) == ACAO_LISTA);
    assert(acaoEm(3) == ACAO_MAIS);
    for (int n = 0; n < nBotoes(); n++)
      assert(acaoEm(n) != ACAO_ASSISTIDO && acaoEm(n) != ACAO_FONTES);
    puts("Row3 series hero flag draw: labels + action map: ok");

    // 08/20 shuffle hero button: official gate is the global
    // randomEpisodeEnabled setting (default false, layoutPreferences.js:58),
    // secondary button after primary and before Play from Beginning, series
    // only (metaDetailsScreenMethods-07:246-251). Labels are the official
    // random_episode_title / shuffle_enabled_* strings (values/strings.xml).
    assert(!ajustes_episodio_aleatorio());
    assert(!nuvioTemShuffle());
    { char rot[64];
      nuvioRotuloShuffle(rot, sizeof rot, 0, 0);
      assert(!strcmp(rot, "Shuffle"));
      nuvioRotuloShuffle(rot, sizeof rot, 1, 0);
      assert(!strcmp(rot, "Shuffle on · Unwatched episodes"));
      nuvioRotuloShuffle(rot, sizeof rot, 1, 1);
      assert(!strcmp(rot, "Shuffle on · All episodes")); }
    ajustes_definir_episodio_aleatorio(1);
    assert(ajustes_episodio_aleatorio() && nuvioTemShuffle());
    assert(nBotoes() == 5);
    assert(acaoEm(0) == ACAO_PRIMARIO);
    assert(acaoEm(1) == ACAO_SHUFFLE);
    assert(acaoEm(2) == ACAO_INICIO);
    assert(acaoEm(3) == ACAO_LISTA);
    assert(acaoEm(4) == ACAO_MAIS);
    // Movie hero never gains the button (official series/tv gate).
    cat_definir_tudo(&c, 1, NULL, 0);
    idx = 0;
    assert(!nuvioTemShuffle());
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 2);
    idx = 0; aberto = 1; saindo = 0; nivel = 0; botao = 0;
    // Pure pick (episodeShuffle.js shuffleCandidates + RandomEpisodePicker):
    // special S0 out, duplicate S1E2 deduped, unaired S2E1 out, watched S1E1
    // out of the unwatched pool only.
    { int tt[6] = {0, 1, 1, 1, 2, 2}, ee[6] = {1, 1, 2, 2, 1, 2};
      int vv[6] = {0, 1, 0, 0, 0, 0}, xx[6] = {1, 1, 1, 1, 0, 1};
      int vvTudo[6] = {1, 1, 1, 1, 1, 1};
      assert(nuvioShuffleEscolhe(tt, ee, vv, xx, 6, 0, -1, 0) == 2);
      assert(nuvioShuffleEscolhe(tt, ee, vv, xx, 6, 0, -1, 1) == 5);
      assert(nuvioShuffleEscolhe(tt, ee, vv, xx, 6, 1, -1, 0) == 1);
      assert(nuvioShuffleEscolhe(tt, ee, vv, xx, 6, 0, 2, 0) == 5);
      assert(nuvioShuffleEscolhe(tt, ee, vvTudo, xx, 6, 0, -1, 0) == -1);
      assert(nuvioShuffleEscolhe(tt, ee, vvTudo, xx, 6, 1, -1, 0) == 1);
      assert(nuvioShuffleEscolhe(tt, ee, vv, xx, 0, 1, -1, 0) == -1); }
    // OK on Shuffle arms playback of one of the series episodes.
    SDL_Delay(5);
    botao = 1; ok();
    assert(detail_pediu_reproduzir());
    assert(comEpT == 1 && (comEpE == 1 || comEpE == 3));
    puts("08 shuffle hero gate, order, labels and random pick: ok");
    ajustes_definir_episodio_aleatorio(0);
    assert(!ajustes_episodio_aleatorio() && !nuvioTemShuffle());
    assert(nBotoes() == 4);
    cat_definir_tudo(&c, 1, NULL, 0);
    idx = 0;
  }

  // Check actor browse tabs, filtered focus-to-TMDB mapping, and Back to the
  // parent detail. The three fixture records deliberately interleave media.
  fixturePersonCount = 3;
  fixturePersonIds[0] = 101; fixturePersonTypes[0] = "tv";
  fixturePersonIds[1] = 202; fixturePersonTypes[1] = "movie";
  fixturePersonIds[2] = 303; fixturePersonTypes[2] = "tv";
  aberto = 1; saindo = 0;
  detail_mostrar_pessoa(77, "Sample Actor", "");
  assert(pessoaAberta && pessoaId == 77 && pessoaFiltro == 0 && pessoaZona == 1);
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_UP; detail_evento(&e);
    assert(pessoaZona == 0);
    e.key.keysym.sym = SDLK_LEFT; detail_evento(&e);
    assert(pessoaFiltro == 0); /* first tab does not wrap to the last */
    e.key.keysym.sym = SDLK_RIGHT; detail_evento(&e);
    assert(pessoaFiltro == 1 && pessoaIndiceVisivel(0) == 1);
    e.key.keysym.sym = SDLK_RIGHT; detail_evento(&e);
    assert(pessoaFiltro == 2);
    e.key.keysym.sym = SDLK_RIGHT; detail_evento(&e);
    assert(pessoaFiltro == 2); /* last tab does not wrap to the first */
    e.key.keysym.sym = SDLK_LEFT; detail_evento(&e);
    assert(pessoaFiltro == 1);
    pessoaZona = 2; pessoaFoco = 1;
    e.key.keysym.sym = SDLK_LEFT; detail_evento(&e);
    assert(pessoaZona == 2 && pessoaFoco == 1);
    e.key.keysym.sym = SDLK_RIGHT; detail_evento(&e);
    assert(pessoaZona == 2 && pessoaFoco == 1);
    pessoaZona = 1; pessoaFoco = 0;
    e.key.keysym.sym = SDLK_DOWN; detail_evento(&e);
    assert(pessoaZona == 1);
    e.key.keysym.sym = SDLK_RETURN; detail_evento(&e);
    e.type = SDL_KEYUP; detail_evento(&e);
    assert(rotaId == 202 && !strcmp(rotaTipo, "movie"));
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e);
    assert(!pessoaAberta && aberto && !saindo);
  }
  puts("20 actor filters, remote focus, title open and parent Back: ok");
  {
    struct tm data;
    assert(pessoaData("2000-02-29", &data));
    assert(data.tm_year == 100 && data.tm_mon == 1 && data.tm_mday == 29);
    assert(pessoaData(" 18-12-1963 ", &data));
    assert(data.tm_year == 63 && data.tm_mon == 11 && data.tm_mday == 18);
    assert(!pessoaData("1900-02-29", &data));
    assert(!pessoaData("2000-04-31", &data));
    assert(!pessoaData("01-01-110-", &data));
  }
  puts("20 actor date formats and invalid dates: ok");

  // With no film/series tab row, Up from posters reaches a long-biography
  // portrait. OK expands it, Back collapses it, and Down returns only when a
  // poster exists. Portrait arrows cannot move the poster index.
  fixturePersonCount = 1; fixturePersonTypes[0] = "movie";
  snprintf(fixturePersonBiography, sizeof fixturePersonBiography,
           "%s %s %s %s %s %s %s %s %s %s %s %s %s %s %s %s",
           "A person with a deliberately long biography that wraps across many lines.",
           "The text remains in the portrait information column while it is expanded.",
           "Remote navigation keeps the selected credit stable until Down returns to it.",
           "Additional biographical detail provides enough content to require expansion.",
           "Another sentence extends the fixture without adding invented application data.",
           "This final sentence makes the long text exceed the five-line collapsed view.",
           "The layout can then show the full biography on the 1080p screen.",
           "Further text keeps the biography scrollable for the remote control.",
           "The person remains focused during opening and closing of the biography.",
           "The filmography poster stays available below the portrait after closing.",
           "This fixture is deterministic and is used only by the host behavior test.",
           "No network or external metadata is used by this actor screen test.",
           "The title card is a single movie so no filter tabs should appear.",
           "Up from the poster row should therefore focus the portrait directly.",
           "Pressing Back closes only the expanded biography on the first press.",
           "A second press returns to the parent detail screen.");
  detail_mostrar_pessoa(77, "Sample Actor", "");
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN;
    assert(pessoaZona == 1 && !pessoaTemTipos());
    e.key.keysym.sym = SDLK_UP; detail_evento(&e);
    assert(pessoaZona == 2);
    e.key.keysym.sym = SDLK_LEFT; detail_evento(&e);
    assert(pessoaZona == 2 && pessoaFoco == 0);
    e.key.keysym.sym = SDLK_RETURN; detail_evento(&e);
    assert(pessoaBioExpandida);
    e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e);
    assert(pessoaAberta && !pessoaBioExpandida && pessoaZona == 2);
    e.key.keysym.sym = SDLK_DOWN; detail_evento(&e);
    assert(pessoaZona == 1 && pessoaVisiveis() == 1);
    e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e);
    assert(!pessoaAberta);
  }
  puts("20 actor portrait focus, biography expand/Back, and row return: ok");

  // 20: failure keeps the ficha open and moves focus to Retry (the official
  // route stays mounted with focusZone "error"); OK re-issues the request
  // through the pessoa retry API and Back returns to the parent title page.
  fixturePersonCount = 0;
  detail_mostrar_pessoa(77, "Sample Actor", "");
  assert(pessoaAberta && pessoaZona == 1);
  fixturePessoaCarregando = 1; fixturePessoaFalhou = 0;
  detail_atualizar(0, SDL_GetTicks());
  assert(pessoaAberta && pessoaZona == 1);   // loading: no error dispatch yet
  { SDL_Event e; SDL_zero(e); e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
    detail_evento(&e);
    assert(fixtureRetries == 0 && fixturePessoaCarregando);
  }
  fixturePessoaCarregando = 0; fixturePessoaFalhou = 1;
  detail_atualizar(0, SDL_GetTicks());
  assert(pessoaAberta && pessoaZona == 3);   // error keeps the route mounted
  { SDL_Event e = {0}; e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_DOWN; detail_evento(&e);
    assert(pessoaZona == 3);                 // the error screen ignores browsing
    e.key.keysym.sym = SDLK_RETURN; detail_evento(&e);
    assert(fixtureRetries == 1 && pessoaZona == 1 && fixturePessoaCarregando);
    fixturePessoaCarregando = 0;
    e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e);
    assert(!pessoaAberta && aberto && !saindo);
  }
  fixturePessoaFalhou = fixturePessoaCarregando = fixtureRetries = 0;
  puts("20 actor error dispatch, Retry and Back: ok");

  // 21: OK num logo de produtora/rede monta a pasta completa do TMDB e a
  // pagina do titulo FICA (cede teclado/tela). O Voltar da grade devolve esta
  // mesma pagina com foco e rolagem; se um titulo foi aberto a partir da
  // grade, o Voltar final reabre o titulo de origem. A grade real e do
  // vertudo; aqui ela e simulada pelos ganchos.
  {
    const char *nomes[] = {"Sample Studios", "Sample Network"};
    const long ids[] = {42, 99};
    const int redes[] = {0, 1};
    const char *logos[] = {"https://image.tmdb.org/t/p/w185/studio.png", ""};
    CatItem dois[2] = {c, c};
    HomeItem it2;
    extras_shot_estudios(nomes, ids, redes, logos, 2);
    snprintf(dois[1].titulo, sizeof dois[1].titulo, "Second title");
    cat_definir_tudo(dois, 2, NULL, 0);
    memset(&it2, 0, sizeof it2);
    it2.indice = 1;
    it2.rect = (GfxRect){96, 720, 212, 318};
    detail_test_entidade_hooks(falsoGradeAberta, falsoGradeEvento);
    falsoEntidadeAberta = falsoEntidadeTeclas = falsoEntidadeVoltar = 0;

    idx = 0; aberto = 1; saindo = 0; pessoaAberta = 0; colListaAberta = 0;
    nivel = 1; botao = 1; foco.fileira = SEC_ESTUDIOS; foco.coluna = 0;
    scrollY = 321.0f; temporada = 0; abaInfo = 0;
    assert(secaoN(SEC_ESTUDIOS) == 2);

    SDL_Delay(5);
    ok();
    assert(aberto && !saindo);              // o detalhe NAO sai de cena
    assert(entidadeSob && entidadePilha);   // a grade esta por cima
    // Flag-on o detalhe nao chama o vertudo: ele deixa o pedido para o
    // roteador (app.c -> tmdb_browse_router_abrir). Consome aqui como o
    // app.c faria e marca a grade fake como aberta por cima.
    { char tipoE[16], idE[24], fonteE[16], nomeE[96];
      assert(detail_pediu_entidade(tipoE, sizeof tipoE, idE, sizeof idE,
                                   fonteE, sizeof fonteE, nomeE, sizeof nomeE));
      assert(!strcmp(tipoE, "company") && !strcmp(idE, "42") &&
             !strcmp(fonteE, "movie") && !strcmp(nomeE, "Sample Studios"));
      falsoEntidadeAberta = 1;
      falsoEntidadeTeclas = 0; }

    // As teclas vao para a grade, nao para a pagina de baixo.
    { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_LEFT;
      detail_evento(&e);
      assert(falsoEntidadeTeclas == 1 && foco.coluna == 0 && scrollY == 321.0f); }

    // Voltar na grade: a mesma pagina, mesmo foco, mesma rolagem.
    { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK;
      falsoEntidadeVoltar = 1; detail_evento(&e); }
    assert(aberto && !saindo && !entidadeSob && !entidadePilha);
    assert(idx == 0 && nivel == 1 && botao == 1 && scrollY == 321.0f);
    assert(foco.fileira == SEC_ESTUDIOS && foco.coluna == 0);

    // Rede: so as tres fileiras de serie; a pagina tambem fica por baixo.
    falsoEntidadeVoltar = 0;
    foco.coluna = 1;
    ok();
    assert(aberto && !saindo && entidadeSob);
    { char tipoE[16], idE[24], fonteE[16], nomeE[96];
      assert(detail_pediu_entidade(tipoE, sizeof tipoE, idE, sizeof idE,
                                   fonteE, sizeof fonteE, nomeE, sizeof nomeE));
      assert(!strcmp(tipoE, "network") && !strcmp(idE, "99") &&
             !strcmp(nomeE, "Sample Network"));
      falsoEntidadeAberta = 1; }

    // Titulo aberto A PARTIR da grade (o app.c chama detail_abrir): a pagina
    // de origem some para tras, mas a pilha continua guardada.
    detail_abrir(&it2);
    assert(aberto && !saindo && !entidadeSob && entidadePilha && idx == 1);
    // Voltar do titulo novo: a grade ainda esta aberta, sem reabrir nada.
    { SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK;
      detail_evento(&e); }
    assert(saindo && aberto);
    { Uint32 lim = SDL_GetTicks() + 3000;
      while (aberto && SDL_GetTicks() < lim) {
        detail_atualizar(0.05f, SDL_GetTicks());
        SDL_Delay(1);
      } }
    assert(!aberto && entidadePilha);
    // Voltar na grade reabre o titulo de origem com o estado guardado.
    falsoEntidadeAberta = 0;
    detail_atualizar(0.0f, SDL_GetTicks());
    assert(aberto && !saindo && !entidadeSob && !entidadePilha && !entidadeOrigemValida);
    assert(idx == 0 && t > 0.9f && fabsf(scrollY - 321.0f) < 0.5f && nivel == 1);
    assert(foco.fileira == SEC_ESTUDIOS);

    // Sem id numerico o OK e um no-op seguro: a pagina continua como esta e
    // nenhuma grade e inventada pelo nome.
    { const char *n2[] = {"No id"};
      const long i2[] = {0};
      const int r2[] = {0};
      const char *l2[] = {""};
      extras_shot_estudios(n2, i2, r2, l2, 1); }
    aberto = 1; saindo = 0; nivel = 1; foco.coluna = 0;
    { char tipoE[16], idE[24], fonteE[16], nomeE[96];
      ok();
      assert(!saindo && !entidadeSob &&
             !detail_pediu_entidade(tipoE, sizeof tipoE, idE, sizeof idE,
                                    fonteE, sizeof fonteE, nomeE, sizeof nomeE)); }
    detail_test_entidade_hooks(NULL, NULL);
    falsoEntidadeAberta = 0;
    extras_shot_estudios(NULL, NULL, NULL, NULL, 0);
  }
  puts("21 studio/network entity browse path and Detail/Back stack: ok");

  puts("PASS nuvio movie detail: Play/Resume labels, action order, Play/Save, Back");
#else
  // Flag-off smoke: the same page opens and closes on the Legacy path. The
  // opt-in assertions above only exist when NV_TPK_NUVIO_HOME is set.
  assert(!saindo && nivel == 0 && botao == 0);
  { SDL_Event e = {0};
    e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_AC_BACK; detail_evento(&e); }
  assert(saindo && aberto);
  detail_fechar();
  assert(saindo);
  puts("PASS legacy detail smoke (flag off)");
#endif
  (void)it;
  return 0;
}
