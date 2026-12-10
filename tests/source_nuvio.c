// Focused source-sheet check: synthetic streams in three resolution groups,
// D-pad order, provider tabs, focused-row expansion, Back, and the opt-in
// 1.4.9 card/panel geometry. No GL window or network. streams.c is included so
// the check reads the exact presentation constants it exercises.
#include "../src/streams.c"
#include "ajustes.h"
#include "plugins.h"
#include "dados.h"
#include "fontefalha.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N 4
static Stream fontesTeste[N];

static void direta(Stream *s, const char *prov, int k, int altura, long mb) {
  memset(s, 0, sizeof *s);
  snprintf(s->provedor, sizeof s->provedor, "%s", prov);
  snprintf(s->rotulo, sizeof s->rotulo, "%s %dp #%d", prov, altura, k);
  snprintf(s->descricao, sizeof s->descricao, "%dp \xE2\x80\xA2 %.1f GB", altura, (double)mb / 1024.0);
  snprintf(s->arquivo, sizeof s->arquivo, "%s.%dp #%d.mkv", prov, altura, k);
  snprintf(s->url, sizeof s->url, "https://%s.invalid/p/%d.mp4", prov, k);
  s->altura = altura;
  s->mp4 = 1;
  s->tamanhoMB = mb;
  s->fileIdx = -1;
}
static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);   // a union {0} leaves key.repeat unspecified
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  stream_folha_evento(&e);
}
static void teclaRepetida(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.repeat = 1;
  e.key.keysym.sym = k;
  stream_folha_evento(&e);
}
static void quadros(int n) {
  for (int i = 0; i < n; i++) stream_folha_atualizar(1.0f / 60, SDL_GetTicks() + i * 16);
}
#ifdef NV_TPK_NUVIO_HOME
// Mesmo FNV-1a de plugins.c, para primear o cache de manifestos em disco
// (plugins-c-<fnv(urlManifesto)>.txt) sem rede.
static unsigned long long fnvPluginsTeste(const char *s) {
  unsigned long long h = 1469598103934665603ULL;
  for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
  return h;
}
#endif

int main(void) {
  char dir[512], cfg[512];
  const char *base = getenv("NUVIO_DADOS");
  assert(base);
  snprintf(dir, sizeof dir, "%s", base);
  snprintf(cfg, sizeof cfg, "%s/ajustes.txt", dir);
  { FILE *f = fopen(cfg, "w"); assert(f);
    fputs("fonteAutoLocal 0\nqualidade 0\nidioma 0\n", f); fclose(f); }
  ajustes_dir(dir);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  layout_tela_definir(1920, 1080);

  direta(&fontesTeste[0], "AIOStreams", 0, 2160, 18842);
  direta(&fontesTeste[1], "Torrentio", 1, 1080, 4710);
  direta(&fontesTeste[2], "MediaFusion", 2, 720, 1843);
  direta(&fontesTeste[3], "AIOStreams", 3, 1080, 8397);
  stream_definir_alvo("home-test-source");
  stream_definir_lista(fontesTeste, N);
  stream_folha_abrir();
  assert(stream_folha_aberta());

  assert(stream_folha_n() >= 3);
#ifdef NV_TPK_NUVIO_HOME
  // 1.4.9 sheet: one flat list in addon order, no resolution group headers,
  // no best-pick promotion, no mark line (the Playing pill lives in the card).
  for (int g = 0; g < FOLHA_GRUPOS; g++) assert(secN[g] == 0);
  assert(nOrdem == N);
  for (int k = 0; k < nOrdem; k++) assert(ordem[k] == k);
  assert(temMarca(0, 0) == 0 && temMarca(1, 0) == 0);

  // Header: the two 1.4.9 pills only, at the padded header row.
  assert(nBotoes() == 2);
  assert(botaoDe(0) == BT_RECARREGAR && botaoDe(1) == BT_FECHAR);
  assert(!strcmp(rotuloBotao(BT_RECARREGAR), "Recarregar"));   // idioma 0 = PT
  assert(!strcmp(rotuloBotao(BT_FECHAR), "Fechar"));
  assert(fabsf(FOLHA_CAB_Y - 48.0f) < 0.01f);
  assert(fabsf(FOLHA_CHIP_H - 80.0f) < 0.01f);
  assert(fabsf(FOLHA_ABAS_Y - 225.0f) < 0.01f);
  assert(fabsf(FOLHA_TOPO - 377.0f) < 0.01f);   // 1080p focus top; folhaOY = 0

  // Card: exact 1.4.9 height (2 desc lines + badge row, no focus expansion).
  assert(fabsf(alturaLinha(0, 0) - (32.0f + 38.0f + 8.0f + 2 * 34.0f + 12.0f + 40.0f + 32.0f)) < 0.01f);

  // Row 4: the loading skeleton card uses that same real card box.
  assert(fabsf(FOLHA_ESQUELETO_H - alturaLinha(0, 0)) < 0.01f);

  // Row 4 resume pill label (official getHeaderMeta, methods-07:171-180):
  // a known position wins the time form, else the percent form; completed
  // (>= the concluido cut) and start-over suppress the pill. idioma 0 = PT.
  { char rot[64], hora[24];
    assert(nuvioRetomadaRotulo(rot, sizeof rot, 754.0f, 3600.0f, 21, 90, 0));
    assert(!strcmp(rot, "Continuar a partir de 12:34"));
    assert(nuvioRetomadaRotulo(rot, sizeof rot, 0.0f, 0.0f, 58, 90, 0));
    assert(!strcmp(rot, "Continuar a partir de 58%"));
    // Sub-second live position is no resume yet: falls back to the percent.
    assert(nuvioRetomadaRotulo(rot, sizeof rot, 0.5f, 3600.0f, 21, 90, 0));
    assert(!strcmp(rot, "Continuar a partir de 21%"));
    assert(!nuvioRetomadaRotulo(rot, sizeof rot, 0.5f, 3600.0f, 0, 90, 0));
    assert(!nuvioRetomadaRotulo(rot, sizeof rot, 3500.0f, 3600.0f, 97, 90, 0));
    assert(!nuvioRetomadaRotulo(rot, sizeof rot, 754.0f, 3600.0f, 21, 90, 1));
    assert(!nuvioRetomadaRotulo(rot, sizeof rot, 0.0f, 0.0f, 0, 90, 0));
    assert(!nuvioRetomadaRotulo(rot, sizeof rot, 0.0f, 0.0f, 95, 90, 0));
    nuvioHoraRetomada(hora, sizeof hora, 3723.0f);
    assert(!strcmp(hora, "1:02:03"));
    nuvioHoraRetomada(hora, sizeof hora, 65.0f);
    assert(!strcmp(hora, "1:05"));
    puts("Row4 resume pill label + skeleton height: ok"); }

  // Row 4 auto-play countdown (methods-05:174-231 + methods-10:178-188):
  // ceil seconds from the deadline, PT count line (idioma 0), arming focuses
  // the chosen row with its card headline, Back cancels and STAYS, any other
  // key cancels and still navigates.
  { char cont[96], cab[256];
    assert(nuvioAutoSegundos(1000, 6000) == 5);
    assert(nuvioAutoSegundos(1001, 6000) == 5);
    assert(nuvioAutoSegundos(5999, 6000) == 1);
    assert(nuvioAutoSegundos(6000, 6000) == 0);
    assert(nuvioAutoSegundos(7000, 6000) == 0);
    nuvioAutoContagem(cont, sizeof cont, 5);
    assert(!strcmp(cont, "Começando em 5s"));
    folhaAutoLigar(0, 30, 1000);
    assert(folhaAutoIdx == 0 && grupo == 1 && foco == linhaDe(0));
    tituloCartaoNuvio(&fontesTeste[0], cab, sizeof cab);
    assert(!strcmp(folhaAutoRot, cab) && folhaAutoRot[0]);
    tecla(SDLK_AC_BACK);                      // Back: cancel, stay on picker
    assert(stream_folha_aberta() && folhaAutoIdx < 0);
    folhaAutoLigar(0, 30, 1000);
    { int f0 = foco;
      tecla(SDLK_DOWN);                       // other key: cancel + navigate
      assert(folhaAutoIdx < 0 && foco == f0 + 1); }
    folhaAutoLigar(-1, 30, 1000);
    assert(folhaAutoIdx < 0);                 // invalid arms nothing
    folhaAutoLigar(0, 0, 1000);
    assert(folhaAutoIdx < 0);
    puts("Row4 auto-play countdown arm/cancel: ok"); }

  // formatBytes: 0 decimals at two digits or bytes, else 1.
  { Stream z; char b[32];
    memset(&z, 0, sizeof z);
    z.tamanhoBytes = (uint64_t)(18.4 * 1024.0 * 1024.0 * 1024.0);
    tamanhoCartaoNuvio(&z, b, sizeof b); assert(!strcmp(b, "18 GB"));
    z.tamanhoBytes = (uint64_t)(4.6 * 1024.0 * 1024.0 * 1024.0);
    tamanhoCartaoNuvio(&z, b, sizeof b); assert(!strcmp(b, "4.6 GB"));
    z.tamanhoBytes = 1024;
    tamanhoCartaoNuvio(&z, b, sizeof b); assert(!strcmp(b, "1.0 KB"));
    z.tamanhoBytes = 500;
    tamanhoCartaoNuvio(&z, b, sizeof b); assert(!strcmp(b, "500 B"));
    z.tamanhoBytes = 0; z.tamanhoMB = 0;
    tamanhoCartaoNuvio(&z, b, sizeof b); assert(b[0] == 0); }
#else
  // The 2160p source is promoted above the groups as the best pick; the
  // remaining rows still form the 1080p and 720p groups with their headers.
  assert(secN[3] > 0);
  assert(secN[5] > 0);
#endif

#ifdef NV_TPK_NUVIO_HOME
  assert(fabsf(FOLHA_W - 1040.0f) < 0.01f);
  assert(fabsf(FOLHA_RAIO - 24.0f) < 0.01f);
  // 1.4.9 focus ring measured one solid pixel + one antialias pixel (2px),
  // not the 4px Legacy ring.
  assert(fabsf(FOLHA_ANEL_FOCO - 2.0f) < 0.01f);
  // 04.5: 1.4.9 backdrop lets the hero show through; Legacy keeps 0.30/0.42.
  assert(fabsf(stream_folha_scrim_alpha(0) - 0.72f) < 0.001f);
  assert(fabsf(stream_folha_scrim_alpha(1) - 0.72f) < 0.001f);
  assert(fabsf(FOLHA_ABAS_H - 88.0f) < 0.01f);
  assert(fabsf(FOLHA_PAD_D - 48.0f) < 0.01f);
  assert(fabsf(FOLHA_TXT - 32.0f) < 0.01f);
  assert(fabsf(FOLHA_LINHA_GAP - 16.0f) < 0.01f);
  assert(FOLHA_ABAS_Y >= FOLHA_CAB_Y + FOLHA_CHIP_H);
#else
  assert(fabsf(FOLHA_W - 820.0f) < 0.01f);
  assert(fabsf(FOLHA_RAIO - 22.0f) < 0.01f);
  assert(fabsf(FOLHA_ABAS_H - 56.0f) < 0.01f);
  assert(fabsf(stream_folha_scrim_alpha(0) - 0.42f) < 0.001f);
  assert(fabsf(stream_folha_scrim_alpha(1) - 0.30f) < 0.001f);
#endif

  quadros(30);
  for (int i = 0; i < N && foco > 0; i++) tecla(SDLK_UP);
  assert(foco == 0);
  for (int i = 1; i < N; i++) {
    tecla(SDLK_DOWN);
    quadros(5);
    assert(foco == i);
  }
  quadros(60);
  assert(abreFoco > 0.9f);            // focused row shows its details
#ifdef NV_TPK_NUVIO_HOME
  { float h0 = linhaH[foco];          // the 1.4.9 card does not expand on focus
    quadros(30);
    assert(fabsf(linhaH[foco] - h0) < 0.01f); }
#endif

  { int antes = filtro;
    tecla(SDLK_RIGHT);
    assert(filtro != antes);
    tecla(SDLK_LEFT);
    assert(filtro == antes);
#ifdef NV_TPK_NUVIO_HOME
    tecla(SDLK_LEFT);                 // no "Where to watch" tab: clamped at 0
    assert(filtro == 0 && filtro >= 0);
#endif
  }

#ifdef NV_TPK_NUVIO_HOME
  // 04.4: the tab row is the four 1.4.9 pills — All + the three fixture
  // providers in addon order, no counts. Walk every tab end to end.
  assert(nProvedores == 4);
  assert(!strcmp(provedores[1], "AIOStreams"));
  assert(!strcmp(provedores[2], "Torrentio"));
  assert(!strcmp(provedores[3], "MediaFusion"));
  for (int i = 1; i < nProvedores; i++) {
    tecla(SDLK_RIGHT);
    assert(filtro == i);
  }
  for (int i = nProvedores - 1; i > 0; i--) {
    tecla(SDLK_LEFT);
    assert(filtro == i - 1);
  }
#endif

#ifdef NV_TPK_NUVIO_HOME
  // 04.7: a reopen over playback restores the SAME target's last tab/row; a
  // fresh open and another title start from the default. The old globals
  // restored on every open and leaked the row index across titles.
  nuvioTesteVoltaDoPlayer = 0;
  stream_folha_abrir();
  { int baseFoco = foco;
    tecla(SDLK_RIGHT);
    assert(filtro == 1);
    { int focoAntes = foco;
      if (foco < nOrdem - 1) { tecla(SDLK_DOWN); assert(foco == focoAntes + 1); } }
    quadros(5);                         // the live snapshot follows the sheet
    int saidaFiltro = filtro, saidaFoco = foco;
    tecla(SDLK_AC_BACK);
    assert(!stream_folha_aberta());
    nuvioTesteVoltaDoPlayer = 1;
    stream_folha_abrir();
    assert(filtro == saidaFiltro && foco == saidaFoco);
    tecla(SDLK_AC_BACK);
    assert(!stream_folha_aberta());
    nuvioTesteVoltaDoPlayer = 0;
    stream_folha_abrir();               // fresh open of the same title
    assert(filtro == 0 && foco == baseFoco);
    // Same target, but the tab left behind no longer exists in the new answer:
    // fall back to a fresh opening instead of restoring a row of another tab.
    tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
    assert(filtro == 2);                // Torrentio
    quadros(5);
    tecla(SDLK_AC_BACK);
    { Stream soAio[2];
      direta(&soAio[0], "AIOStreams", 30, 2160, 18842);
      direta(&soAio[1], "AIOStreams", 31, 1080, 8397);
      stream_definir_lista(soAio, 2);   // same alvo, no Torrentio pill
      nuvioTesteVoltaDoPlayer = 1;
      stream_folha_abrir();
      assert(filtro == 0);
      tecla(SDLK_AC_BACK);
    }
    // Leave this title on another tab, then open a different target over
    // playback: that tab/row belong to the previous list, not to this one.
    stream_definir_lista(fontesTeste, N);   // fixture list back, same target
    nuvioTesteVoltaDoPlayer = 0;
    stream_folha_abrir();                   // fresh open
    tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
    assert(filtro == 2);
    quadros(5);
    tecla(SDLK_AC_BACK);
    { Stream outra[3];
      direta(&outra[0], "AIOStreams", 20, 2160, 18842);
      direta(&outra[1], "Torrentio", 21, 1080, 4710);
      direta(&outra[2], "MediaFusion", 22, 720, 1843);
      stream_definir_alvo("outro-titulo");
      stream_definir_lista(outra, 3);
      nuvioTesteVoltaDoPlayer = 1;
      stream_folha_abrir();
      assert(filtro == 0);              // not the other title's tab 2
      tecla(SDLK_AC_BACK);
    }
    // Put the fixture back for the checks that follow and leave the sheet open.
    stream_definir_alvo("home-test-source");
    stream_definir_lista(fontesTeste, N);
    nuvioTesteVoltaDoPlayer = -1;
    stream_folha_abrir();
    assert(filtro == 0);
    puts("Back from playback restores only the same target: ok");
  }

  // 04.6: empty tab. Select MediaFusion, then publish an answer with no
  // MediaFusion sources and reopen: the pill must survive with zero sources
  // and the sheet must show the empty message, not snap back to "All".
  for (int i = filtro; i < nProvedores - 1; i++) tecla(SDLK_RIGHT);
  assert(filtro == 3);
  { Stream sozinhas[2];
    direta(&sozinhas[0], "AIOStreams", 10, 2160, 18842);
    direta(&sozinhas[1], "Torrentio", 11, 1080, 4710);
    // Rebuild the answer with the sheet open (stream_folha_abrir would reset
    // the selected tab); the tab must survive the empty result.
    stream_atualizar_lista(sozinhas, 2);
    assert(nProvedores == 4);
    assert(filtro == 3);
    assert(!strcmp(provedores[3], "MediaFusion"));
    assert(nFiltrados() == 0);
    assert(!strcmp(stream_folha_vazio_mensagem(0, 0, NULL),
                   i18n("Nenhuma fonte disponível")));
    assert(!strcmp(stream_folha_vazio_mensagem(0, 1, NULL),
                   i18n("Nenhuma fonte passa pelos filtros")));
    assert(!strcmp(stream_folha_vazio_mensagem(0, 0, "filtered"), "filtered"));
    puts("empty provider tab keeps its pill and shows empty state: ok");
  }
  // A failed source stays in the sheet; only the automatic player skips it.
  filtro = 0;
  { int nf = nFiltrados();
    assert(nf == 2);
    stream_vod_falhou(0);
    assert(nFiltrados() == nf);
    assert(stream_vod_falhou_ha(0) >= 0);
    assert(!stream_automatico_disponivel(0));
    puts("failed source stays visible; automatic falls back: ok");
  }

  // 04.6: the failed-request panel (streamScreenMethods-09-render.js:112-127).
  // The gate follows the official render chain: rows in view or a local cause
  // (quality filter, chips) never show it; only a real request failure with
  // no rows in the tab does. The failure is injected through the shot hook.
  assert(stream_folha_erro_ativo() == 0);          // rows in view
  filtro = 3;                                      // empty MediaFusion tab
  assert(nFiltrados() == 0);
  assert(stream_folha_erro_ativo() == 0);          // empty tab, request healthy
  addons_shot_fontes_falharam(1, 0);
  assert(addons_fontes_falharam());
  assert(stream_folha_erro_ativo() == 1);
  { char causa[160];
    assert(addons_motivo_vazio(causa, sizeof causa));   // the panel's message
    // The reason must be the real request failure, not the unrelated
    // "no source add-on installed" copy (the shot hook now fills the
    // installed/enabled/queried counters as a real search would).
    assert(!strcmp(causa, "1 sem este título · 1 sem resposta")); }
  // The error panel belongs on All when the actual request returned no rows.
  // A provider with no returned streams has no tab after a fresh open, so
  // don't try to navigate to the stale MediaFusion tab from the prior result.
  // The list group acts as Retry (data-stream-row="0") and OK re-asks addons.
  tecla(SDLK_AC_BACK);
  assert(!stream_folha_aberta());
  stream_atualizar_lista(NULL, 0);
  addons_shot_fontes_falharam(1, 0);
  stream_folha_abrir();
  assert(grupo == 1 && foco == 0);
  assert(filtro == 0 && nFiltrados() == 0);
  assert(stream_folha_erro_ativo() == 1);
  teclaRepetida(SDLK_RETURN);
  assert(stream_folha_recarregar() == 0);   // held OK does not re-arm Retry
  tecla(SDLK_RETURN);
  assert(stream_folha_recarregar() == 1);
  assert(stream_folha_recarregar() == 0);
  // A local cause keeps its own message instead of the request panel.
  addons_shot_fontes_falharam(0, 0);
  assert(stream_folha_erro_ativo() == 0);
  filtro = 0;
  puts("failed-request panel gates, focuses and retries: ok");

  // Row 4 countdown expiry (methods-05:193-205): armed on the fixture list,
  // the sheet tick plays the chosen stream through the normal choice path
  // exactly at the deadline, never before.
  stream_definir_alvo("home-test-source");
  stream_definir_lista(fontesTeste, N);
  stream_folha_abrir();
  folhaAutoLigar(1, 5, 100000);
  assert(folhaAutoIdx == 1);
  stream_folha_atualizar(1.0f / 60, 104999);
  assert(stream_folha_aberta() && folhaAutoIdx == 1 && escolha < 0);
  stream_folha_atualizar(1.0f / 60, 105000);
  assert(!stream_folha_aberta() && folhaAutoIdx < 0);
  { int esc = -1;
    assert(stream_folha_escolheu(&esc) && esc == 1); }
  puts("Row4 auto-play countdown expiry plays the armed stream: ok");
#endif

  tecla(SDLK_AC_BACK);
  assert(!stream_folha_aberta());

#ifdef NV_TPK_NUVIO_HOME
  // #29: group-by-repository applied in Streams. Prime the plugins state
  // file (agrupar on) and both manifest caches on disk, load the real
  // plugins.c, then scrapers of one repository share one provider tab
  // named after it; toggling grouping off splits them per scraper again.
  {
    static const char *const manA =
      "{\"name\":\"Repo A\",\"scrapers\":["
      "{\"id\":\"scr-a1\",\"name\":\"Scraper A1\",\"filename\":\"a1.js\",\"supportedTypes\":[\"movie\"]},"
      "{\"id\":\"scr-a2\",\"name\":\"Scraper A2\",\"filename\":\"a2.js\",\"supportedTypes\":[\"movie\"]}]}";
    static const char *const manB =
      "{\"name\":\"Repo B\",\"scrapers\":["
      "{\"id\":\"scr-b1\",\"name\":\"Scraper B1\",\"filename\":\"b1.js\",\"supportedTypes\":[\"movie\"]}]}";
    const char *const urls[2] = { "https://repo-a.invalid/manifest.json",
                                  "https://repo-b.invalid/manifest.json" };
    const char *const mans[2] = { manA, manB };
    char caminho[512], estado[512] = "";
    const char *dd;
    dados_iniciar(NULL);
    dd = dados_dir(); assert(dd && *dd);
    int p;
    for (p = 0; p < 2; p++)
      snprintf(estado + strlen(estado), sizeof estado - strlen(estado),
               "repo\t1\tNUVIO_JS\tRepo %c\t%s\n", 'A' + p, urls[p]);
    for (p = 0; p <= 1; p++) {
      FILE *f;
      snprintf(caminho, sizeof caminho, "%s/plugins-00000000-p%d.txt", dd, p);
      f = fopen(caminho, "w"); assert(f);
      fprintf(f, "ligado\t1\nagrupar\t1\nrev\t0\t0\n%s", estado);
      fclose(f);
    }
    for (p = 0; p < 2; p++) {
      FILE *f;
      snprintf(caminho, sizeof caminho, "%s/plugins-c-%016llx.txt", dd,
               fnvPluginsTeste(urls[p]));
      f = fopen(caminho, "w"); assert(f);
      fprintf(f, "//nvcache %ld\n%s", (long)time(NULL), mans[p]);
      fclose(f);
    }
    plugins_iniciar();
    assert(plugins_agrupar() == 1);
    { char nomeRepo[96];
      assert(plugins_scraper_repositorio("scr-a2", nomeRepo, sizeof nomeRepo) == 0);
      assert(!strcmp(nomeRepo, "Repo A"));
      assert(plugins_scraper_repositorio("scr-b1", nomeRepo, sizeof nomeRepo) == 1);
      assert(plugins_scraper_repositorio("inexistente", nomeRepo, sizeof nomeRepo) < 0); }

    { static Stream fontesTodas[N + 3];
      int j;
      for (j = 0; j < N; j++) fontesTodas[j] = fontesTeste[j];
      direta(&fontesTodas[N + 0], "Scraper A1", 0, 1080, 2048);
      snprintf(fontesTodas[N + 0].bingeGroup, sizeof fontesTodas[N + 0].bingeGroup,
               "nuvio-plugin|scr-a1|1080p");
      fontefalha_addon_chave("plugin:scr-a1", fontesTodas[N + 0].addonChave,
                             sizeof fontesTodas[N + 0].addonChave);
      direta(&fontesTodas[N + 1], "Scraper A2", 1, 720, 1024);
      snprintf(fontesTodas[N + 1].bingeGroup, sizeof fontesTodas[N + 1].bingeGroup,
               "nuvio-plugin|scr-a2|720p");
      fontefalha_addon_chave("plugin:scr-a2", fontesTodas[N + 1].addonChave,
                             sizeof fontesTodas[N + 1].addonChave);
      direta(&fontesTodas[N + 2], "Scraper B1", 2, 1080, 2048);
      snprintf(fontesTodas[N + 2].bingeGroup, sizeof fontesTodas[N + 2].bingeGroup,
               "nuvio-plugin|scr-b1|1080p");
      fontefalha_addon_chave("plugin:scr-b1", fontesTodas[N + 2].addonChave,
                             sizeof fontesTodas[N + 2].addonChave);

      stream_definir_alvo("home-test-source");
      stream_definir_lista(fontesTodas, N + 3);
      stream_folha_abrir();
      assert(stream_folha_aberta());
      // Todos + three fixture addons + one tab per repository.
      assert(nProvedores == 6);
      assert(!strcmp(provedores[4], "Repo A"));
      assert(!strcmp(provedores[5], "Repo B"));
      for (j = 1; j < nProvedores; j++) {
        assert(strcmp(provedores[j], "Scraper A1") != 0);
        assert(strcmp(provedores[j], "Scraper A2") != 0);
        assert(strcmp(provedores[j], "Scraper B1") != 0);
      }
      filtro = 4; assert(nFiltrados() == 2);   // both Repo A scrapers
      filtro = 5; assert(nFiltrados() == 1);   // Repo B alone

      plugins_definir_agrupar(0);
      filtro = 0;
      atualizarProvedores();
      assert(nProvedores == 7);
      assert(!strcmp(provedores[4], "Scraper A1"));
      assert(!strcmp(provedores[5], "Scraper A2"));
      assert(!strcmp(provedores[6], "Scraper B1"));
      filtro = 4; assert(nFiltrados() == 1);
      plugins_definir_agrupar(1);
      filtro = 0;
      tecla(SDLK_AC_BACK);
      assert(!stream_folha_aberta());
    }
    puts("#29 group-by-repository provider tabs: ok");
  }
#endif

  // Sheet scale is the interface x text product (gfx.h). A fresh preview has
  // no saved scale: 1.4.9 renders at full 1080p, Legacy keeps its 85% default.
  // Explicit user choices, including an explicit 85%, are still honoured.
  { char cfg2[512];
    snprintf(cfg2, sizeof cfg2, "%s/ajustes.txt", dir);
    { FILE *f = fopen(cfg2, "w"); assert(f); fputs("idioma 0\n", f); fclose(f); }
    ajustes_dir(dir);
#ifdef NV_TPK_NUVIO_HOME
    assert(fabsf(ajustes_escala_texto() - 1.0f) < 0.001f);      // fresh: 100%
    { FILE *f = fopen(cfg2, "w"); assert(f);
      fputs("escalaTextoLocal 1\nescalaTextoVersaoLocal 1\n", f); fclose(f); }
    ajustes_dir(dir);
    assert(fabsf(ajustes_escala_texto() - 0.9f) < 0.001f);      // explicit 90% wins
#else
    assert(fabsf(ajustes_escala_texto() - 0.85f) < 0.001f);     // Legacy default
#endif
    gfx_escala_txt_definir(ajustes_escala_texto());
    gfx_escala_ui_definir(ajustes_tamanho_ui());
    assert(fabsf(gfx_escala_ui() / gfx_escala_ui_base() - ajustes_escala_texto()) < 0.001f);
  }

  puts("PASS source sheet: rows ordered, tabs, focused expansion, Back"
#ifdef NV_TPK_NUVIO_HOME
       "; flat 1.4.9 list, two header pills, exact card height, formatBytes, 100% fresh scale"
#endif
  );
  return 0;
}
