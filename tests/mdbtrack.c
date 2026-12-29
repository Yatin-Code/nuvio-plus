// Host tests for mdbtrack.c: watched/playback/dropped decoding, alias-sibling
// producer wiring into idirmaos (T135), playback projection & drop filtering
// (D09), 80% completion threshold (S256), and Supabase bypass guard (T077).
#include "mdbtrack.h"
#include "idirmaos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int contem(char arr[][IDIRMAOS_ALIAS_MAX], int n, const char *alvo) {
  for (int i = 0; i < n; i++)
    if (!strcmp(arr[i], alvo)) return 1;
  return 0;
}

int main(void) {
  MdbTrackLinha w[16], pb[16], proj[16];
  MdbTrackDrop drops[8];
  int nw = 0, npb = 0, nd = 0, nproj = 0;

  // 1. Decode /sync/watched with movie, show + nested season/episode, missing timestamp skip.
  {
    const char *json =
      "{"
      "\"movies\":["
        "{\"movie\":{\"title\":\"Alpha\",\"ids\":{\"imdb\":\"tt100\",\"tmdb\":10}},\"last_watched_at\":\"2026-10-01T10:00:00Z\"},"
        "{\"movie\":{\"title\":\"NoTime\",\"ids\":{\"imdb\":\"tt101\"}}}"
      "],"
      "\"shows\":["
        "{\"show\":{\"title\":\"Beta\",\"ids\":{\"imdb\":\"tt200\",\"tmdb\":20,\"tvdb\":200}},\"watched_at\":\"2026-10-02T00:00:00Z\","
          "\"seasons\":[{\"number\":1,\"episodes\":["
            "{\"number\":2,\"title\":\"Ep2\",\"ids\":{\"tmdb\":999,\"tvdb\":888},\"last_watched_at\":\"2026-10-03T12:00:00Z\"}"
          "]}]"
        "}"
      "]"
      "}";
    assert(mdbtrack_decodificar_watched(json, w, 16, &nw) == 0);
    assert(nw == 3);
    assert(w[0].tipo == MDBT_MOVIE && !strcmp(w[0].ids.imdb, "tt100") && w[0].ids.tmdb == 10);
    assert(w[1].tipo == MDBT_SHOW && !strcmp(w[1].ids.imdb, "tt200") && w[1].ids.tvdb == 200);
    assert(w[2].tipo == MDBT_EPISODE && w[2].season == 1 && w[2].episode == 2);
    assert(w[2].epTmdb == 999 && w[2].epTvdb == 888 && !strcmp(w[2].title, "Ep2"));
  }

  // 2. Fail closed on invalid watched payload / missing keys / invalid season.
  {
    int tmp = 0;
    assert(mdbtrack_decodificar_watched("{}", w, 16, &tmp) == -1);
    assert(mdbtrack_decodificar_watched("[]", w, 16, &tmp) == -1);
    assert(mdbtrack_decodificar_watched(
      "{\"shows\":[{\"show\":{\"ids\":{\"imdb\":\"tt1\"}},\"seasons\":[{\"number\":-1,\"episodes\":[]}]}]}",
      w, 16, &tmp) == -1);
  }

  // 3. Decode /sync/playback with movie & episode, validate 0..100 progress.
  {
    const char *json =
      "["
        "{\"id\":1,\"type\":\"movie\",\"progress\":85.5,\"paused_at\":\"2026-10-01T12:00:00Z\",\"movie\":{\"ids\":{\"imdb\":\"tt100\",\"tmdb\":10}}},"
        "{\"id\":2,\"type\":\"episode\",\"progress\":50,\"updated_at\":\"2026-10-05T00:00:00Z\",\"show\":{\"ids\":{\"imdb\":\"tt200\",\"tvdb\":200}},\"episode\":{\"season\":1,\"number\":2,\"title\":\"Ep2\"}},"
        "{\"id\":3,\"type\":\"episode\",\"progress\":40,\"paused_at\":\"2026-10-05T00:00:00Z\",\"show\":{\"ids\":{\"tmdb\":30}},\"episode\":{\"season\":2,\"number\":1}}"
      "]";
    assert(mdbtrack_decodificar_playback(json, pb, 16, &npb) == 0);
    assert(npb == 3);
    assert(pb[0].tipo == MDBT_MOVIE && pb[0].progress == 85.5);
    assert(pb[1].tipo == MDBT_EPISODE && pb[1].season == 1 && pb[1].episode == 2);
    assert(pb[2].tipo == MDBT_EPISODE && pb[2].ids.tmdb == 30 && pb[2].season == 2);

    int tmp = 0;
    assert(mdbtrack_decodificar_playback(
      "[{\"id\":1,\"type\":\"movie\",\"progress\":101,\"paused_at\":\"2026-10-01T12:00:00Z\",\"movie\":{\"ids\":{\"imdb\":\"tt1\"}}}]",
      pb, 16, &tmp) == -1);
    assert(mdbtrack_decodificar_playback("{}", pb, 16, &tmp) == -1);
  }

  // 4. Decode dropped shows & seasons.
  {
    const char *dShow = "{\"shows\":[{\"show\":{\"ids\":{\"tmdb\":30}}}]}";
    const char *dSeason = "{\"seasons\":[{\"show\":{\"ids\":{\"imdb\":\"tt200\"}},\"season\":{\"number\":1}}]}";
    assert(mdbtrack_decodificar_dropped(dShow, 0, drops, 8, &nd) == 0);
    assert(nd == 1 && drops[0].season == -1 && drops[0].ids.tmdb == 30);
    int nd2 = 0;
    assert(mdbtrack_decodificar_dropped(dSeason, 1, drops + 1, 7, &nd2) == 0);
    assert(nd2 == 1 && drops[1].season == 1 && !strcmp(drops[1].ids.imdb, "tt200"));
    nd += nd2;
  }

  // 5. Project playback: pb[0] is newer than watched movie (kept), pb[1] is newer than watched ep (kept),
  //    pb[2] is hidden by whole-show drop on tmdb:30.
  {
    nproj = mdbtrack_projetar_playback(w, nw, pb, npb, drops, nd, proj, 16);
    assert(nproj == 1); // pb[0] kept; pb[1] hidden by dropped season 1; pb[2] hidden by dropped show tmdb:30
    assert(proj[0].tipo == MDBT_MOVIE && !strcmp(proj[0].ids.imdb, "tt100"));

    // Without season drop: pb[1] is kept (2026-10-05 > 2026-10-03).
    nproj = mdbtrack_projetar_playback(w, nw, pb, npb, drops, 1, proj, 16);
    assert(nproj == 2);
    assert(proj[1].tipo == MDBT_EPISODE && proj[1].season == 1 && proj[1].episode == 2);

    // Watched newer than playback suppresses playback row.
    MdbTrackLinha wNew = w[0];
    wNew.updatedAtMs = pb[0].updatedAtMs + 1000;
    nproj = mdbtrack_projetar_playback(&wNew, 1, pb, 1, NULL, 0, proj, 16);
    assert(nproj == 0);
  }

  // 6. T135 sibling producer feeds idirmaos under "mdblist" (movies skipped).
  {
    idirmaos_limpar("mdblist");
    int reg = mdbtrack_registrar_irmaos(w, nw, pb, npb);
    assert(reg >= 2);
    char ir[8][IDIRMAOS_ALIAS_MAX];
    int ni = idirmaos_irmaos("mdblist", "tt200", ir, 8);
    assert(contem(ir, ni, "imdb:tt200"));
    assert(contem(ir, ni, "tmdb:20"));
    assert(contem(ir, ni, "tvdb:200"));
    // Movie tt100 must NOT create siblings.
    assert(idirmaos_irmaos("mdblist", "tt100", ir, 8) == 0);
    idirmaos_limpar("mdblist");
  }

  // 7. S256/D09 MDBList 80% threshold boundary.
  {
    int done = 0, wip = 0;
    mdbtrack_classificar_progresso(80.0, 100.0, 0, 0, &done, &wip);
    assert(done == 1 && wip == 0);
    mdbtrack_classificar_progresso(79.9, 100.0, 0, 0, &done, &wip);
    assert(done == 0 && wip == 1);
    // Provider playback row stays in-progress even >= 80%.
    mdbtrack_classificar_progresso(85.0, 100.0, 0, 1, &done, &wip);
    assert(done == 0 && wip == 1);
  }

  // 8. T077 watched-items Supabase bypass guard.
  {
    assert(mdbtrack_deve_pular_supabase(1, 1) == 1);
    assert(mdbtrack_deve_pular_supabase(1, 0) == 0);
    assert(mdbtrack_deve_pular_supabase(0, 1) == 0);
    assert(mdbtrack_deve_pular_supabase(0, 0) == 0);
  }

  puts("mdbtrack: PASS");
  return 0;
}
