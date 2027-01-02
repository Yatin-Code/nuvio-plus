// Nuvio Plus native playback regression tests. These include known differences from 1.8.2.
// resume, completion/content-end, duration sanity and seek-recovery rules,
// exercised through the pure helpers of src/player.c and src/video_seekretry.h.
// Reference: reference-js/domain/model/watchProgress.js,
// core/player/playerContentEndPolicy.js, core/player/sourceFallback.js.
#include "player.h"
#include "video_seekretry.h"
#include "seekgesto.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_chapters_scroll(void) {
  const float scales[] = {0.5f, 0.75f, 1.0f, 2.0f};
  for (unsigned i = 0; i < sizeof scales / sizeof scales[0]; ++i) {
    float s = scales[i], step = 112.0f * s, row = 96.0f * s, viewport = 948.0f * s;
    float scroll = player_chapters_scroll(0, 9, step, row, viewport);
    assert(scroll == 156.0f * s);
    assert(9 * step + row - scroll == viewport);
    assert(player_chapters_scroll(scroll, 8, step, row, viewport) == scroll);
    assert(player_chapters_scroll(scroll, 1, step, row, viewport) == step);
    assert(player_chapters_scroll(scroll, 0, step, row, viewport) == 0);
  }
}

int main(void) {
  test_chapters_scroll();

  // ---- RESUME (watchProgress.js resolveWatchProgressResumePositionMs) ----
  // Saved seconds resume only when the catalog percent agrees with them.
  assert(player_regra_retomada_inicial(612.345, 1800, 34, 90) == 612.345);
  // Catalog marks it completed: JS isWatchProgressCompleted -> never resumes.
  assert(player_regra_retomada_inicial(612, 1800, 90, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 1800, 95, 90) == 0.0);
  // No catalog progress at all: nothing to resume from.
  assert(player_regra_retomada_inicial(612, 1800, 0, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 1800, -5, 90) == 0.0);
  // Degenerate durations/positions.
  assert(player_regra_retomada_inicial(0, 1800, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(-1, 1800, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 0, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 1, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 612, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(700, 612, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(NAN, 1800, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, NAN, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(INFINITY, 1800, 34, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, INFINITY, 34, 90) == 0.0);
  // Signed 32-bit millisecond limit, expressed in seconds.
  assert(player_regra_retomada_inicial(2147484, 5000000, 43, 90) == 0.0);
  // Percent-only resume (JS PERCENT_ONLY_RESUME_SOURCES): a catalog percent
  // that disagrees with the saved seconds by >= 1 point waits for the real
  // duration instead of seeking to a wrong absolute second.
  assert(player_regra_retomada_inicial(612, 1800, 50, 90) == 0.0);
  assert(player_regra_retomada_inicial(612, 1800, 33, 90) == 0.0);
  // Just under one point of disagreement still resumes (catalog rounds ints).
  assert(player_regra_retomada_inicial(612.345, 1800, 35, 90) == 612.345);
  // concluido is the user bar (ajustes_cw_concluido, 70..98): below it resumes.
  assert(player_regra_retomada_inicial(612, 1800, 34, 70) == 612.0);

  // ---- VISTO (watchProgress.js: fraction >= 0.9 to complete) ----
  // player_regra_visto: watched seconds must cover 90% of the played span,
  // plus 3 s of sampling slack, and base plus played time of at least 2 min.
  int chegou = 0;
  assert(!player_regra_visto(0, 100, 100, 1, &chegou) && chegou);      // <120 s watched
  assert(!player_regra_visto(2295, 5, 2400, 1, &chegou) && !chegou);   // seek to end
  assert(player_regra_visto(2295, 105, 2400, 1, &chegou) && chegou);
  assert(player_regra_visto(5700, 90, 5790, 1, &chegou) && chegou);
  assert(!player_regra_visto(2295, 105, 2400, 0, &chegou) && chegou);  // no end signal
  player_regra_visto(0, 897, 1000, 0, &chegou); assert(chegou);        // 897+3>=900
  player_regra_visto(0, 896, 1000, 0, &chegou); assert(!chegou);       // 896+3<900
  assert(!player_regra_visto(0, 1110, 1260, 1, &chegou));               // skip jump not summed
  assert(player_regra_visto(0, 1260, 1260, 1, &chegou));
  // Exact 120 s watched minimum: 119.9 fails, 120 passes (with fim+chegou).
  assert(!player_regra_visto(0, 119.9, 130, 1, &chegou));
  assert(player_regra_visto(0, 120, 130, 1, &chegou));
  // Coverage edge: 90% of the span minus the 3 s slack.
  assert(player_regra_visto(0, 177, 200, 1, &chegou));                // 177+3>=180
  assert(!player_regra_visto(0, 176.9, 200, 1, &chegou));

  // ---- CONTENT END / NEXT EPISODE (playerContentEndPolicy + nextEpisodeRules) ----
  // No marker: the estimate is a fixed time before the end, never a percent.
  // < 2 min is not an episode (error clip / placeholder duration).
  assert(!player_regra_proximo(100, 100, 0));
  assert(!player_regra_proximo(60, 119, 0));
  // Short episode (< 10 min): 15 s estimate.
  assert(player_regra_proximo(290, 300, 0));
  assert(!player_regra_proximo(284, 300, 0));
  // Regular episode: 50 s estimate.
  assert(player_regra_proximo(1270, 1320, 0));
  assert(!player_regra_proximo(1269, 1320, 0));
  // Accepted credits marker (within the sanity window) rules alone: the card
  // waits for the marker even where the estimate would have fired earlier.
  assert(player_regra_proximo(1300, 1320, 1300));   // pos == cred
  assert(!player_regra_proximo(1299, 1320, 1300));
  assert(!player_regra_proximo(1260, 1320, 1300));  // estimate alone would fire
  // Rejected marker (starts too early for the duration): falls back to estimate.
  assert(!player_regra_proximo(500, 1500, 1100));   // 1000 s left, refused marker
  assert(player_regra_proximo(1450, 1500, 1100));   // estimate still fires at end
  // Credits from a longer release should not hide the next-episode card.
  assert(!player_regra_proximo(2377, 2428, 2506));
  assert(player_regra_proximo(2378, 2428, 2506));
  assert(player_regra_proximo(2405, 2428, 2506));
  assert(player_regra_proximo(2378, 2428, 2428));
  // Marker past the reported duration still resolves by absolute position:
  // posSeg is real seconds and can pass a wrong (short) duration.
  assert(!player_regra_proximo(530, 536, 1335));
  assert(player_regra_proximo(1340, 536, 1335));
  // S202/S203: threshold modes (0=PERCENTAGE 97..100, 1=MINUTES_BEFORE_END 0..3.5).
  assert(!player_regra_proximo_limiar(1300, 1320, 0, 0, 99.0, 2.0));
  assert(player_regra_proximo_limiar(1307, 1320, 0, 0, 99.0, 2.0));
  assert(player_regra_proximo_limiar(1287, 1320, 0, 0, 97.5, 2.0));
  assert(!player_regra_proximo_limiar(1286, 1320, 0, 0, 97.5, 2.0));
  // Clamp below 97 -> 97%, above 100 -> 100%.
  assert(player_regra_proximo_limiar(97.0, 100.0, 0, 0, 50.0, 2.0));
  assert(!player_regra_proximo_limiar(96.9, 100.0, 0, 0, 50.0, 2.0));
  assert(!player_regra_proximo_limiar(99.9, 100.0, 0, 0, 105.0, 2.0));
  assert(player_regra_proximo_limiar(100.0, 100.0, 0, 0, 105.0, 2.0));
  // MINUTES_BEFORE_END (default 2 min = 120 s; clamp 0..3.5 min = 0..210 s).
  assert(!player_regra_proximo_limiar(1199, 1320, 0, 1, 99.0, 2.0));
  assert(player_regra_proximo_limiar(1200, 1320, 0, 1, 99.0, 2.0));
  assert(player_regra_proximo_limiar(1110, 1320, 0, 1, 99.0, 9.0));
  assert(!player_regra_proximo_limiar(1109, 1320, 0, 1, 99.0, 9.0));
  // Zero minutes before end fires only at duration.
  assert(!player_regra_proximo_limiar(1319.9, 1320, 0, 1, 99.0, -1.0));
  assert(player_regra_proximo_limiar(1320.0, 1320, 0, 1, 99.0, -1.0));
  // Accepted credits marker takes precedence; beyond end+epsilon returns 0.
  assert(!player_regra_proximo_limiar(1260, 1320, 1300, 1, 99.0, 2.0));
  assert(player_regra_proximo_limiar(1300, 1320, 1300, 1, 99.0, 2.0));
  assert(!player_regra_proximo_limiar(1322, 1320, 0, 0, 99.0, 2.0));
  assert(!player_regra_proximo_limiar(-1, 1320, 0, 0, 99.0, 2.0));
  // Duration sanity: pipeline duration < 1/3 of catalog runtime (>= 15 min).
  assert(player_duracao_suspeita(536, 2280));
  assert(!player_duracao_suspeita(1290, 2280));     // catalog rounding
  assert(!player_duracao_suspeita(536, 0));         // no catalog runtime
  assert(!player_duracao_suspeita(200, 600));       // catalog too short
  assert(!player_duracao_suspeita(0, 2280));

  // ---- RULE_CONCLUIU (issue #100: one number, the card's) ----
  assert(!player_regra_concluiu(0, 0, 0));
  assert(!player_regra_concluiu(14.99, 30, 0));
  assert(player_regra_concluiu(15, 30, 0));
  assert(!player_regra_concluiu(475, 536, 1335));
  assert(!player_regra_concluiu(476, 536, 1335));
  // Native next-card marker differs from the web five-second tolerance.
  assert(!player_regra_proximo(1195, 1320, 1200));
  assert(player_regra_proximo(1200, 1320, 1200));
  assert(player_regra_concluiu(1300, 1350, 0));     // 50 s grace at end
  assert(player_regra_concluiu(3450, 3600, 3450));  // at credits marker
  assert(!player_regra_concluiu(2600, 3000, 2700)); // before marker
  assert(player_regra_concluiu(2700, 3000, 2700));
  // Grace never fires before half the duration.
  assert(!player_regra_concluiu(100, 300, 0));
  assert(player_regra_concluiu(250, 300, 0));       // pos>=240 && >=150 -> 1
  // Marker way past reported duration: completion only at the marker.
  assert(!player_regra_concluiu(476, 536, 1335));
  assert(player_regra_concluiu(1335, 536, 1335));

  // ---- SEEK RECOVERY (tizenAvPlayBackendRecovery / seek retry rows) ----
  // A refused seek is not a dead source: 500 / 1500 / 3000 ms backoff, then
  // give up and keep playing — never a source failure.
  { NvSeekRetry s = {0, 0};
    assert(nv_seek_e_recusa(700, 0) && nv_seek_e_recusa(-1, 1) && !nv_seek_e_recusa(100, 0));
    assert(nv_seek_recusado(&s) == 500);
    assert(nv_seek_recusado(&s) == 1500);
    assert(nv_seek_recusado(&s) == 3000);
    assert(!s.desistiu);
    assert(nv_seek_recusado(&s) == 0 && s.desistiu);
    nv_seek_zerar(&s);
    assert(!s.desistiu && nv_seek_recusado(&s) == 500);
    nv_seek_ok(&s); assert(s.falhas == 0); }

  // ---- SEEK GESTURE shipped tuning (SEEKG_PADRAO, owner 20/10) ----
  { SeekParams p = SEEKG_PADRAO; SeekGesto g; int m;
    seekgesto_zerar(&g);
    assert(seekgesto_tecla(&g, &p, 1, 1000, 3600.0f, &m) == 5.0f);
    assert(m == SEEKG_TOQUE); }

  puts("player182 state: PASS (resume, visto, content-end, duration, seek retry)");
  return 0;
}
