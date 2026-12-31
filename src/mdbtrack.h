// MDBList tracking-row codec, sibling-group producer, projection, and
// Supabase watched-items bypass guard (T135, T077, D09, S256).
// Mirrors mdbListTrackingCodec.js, mdbListTrackingProjection.js, and
// watchedItemsMdblistGuard.test.mjs.
#ifndef NV_MDBTRACK_H
#define NV_MDBTRACK_H

#include "mdbrecibo.h"

typedef enum {
  MDBT_MOVIE = 0,
  MDBT_SHOW,
  MDBT_SEASON,
  MDBT_EPISODE
} MdbTrackTipo;

typedef struct {
  MdbTrackTipo tipo;
  MdbIds ids;
  int season;                // -1 for movie/show
  int episode;               // -1 for movie/show/season
  long epTmdb, epTvdb;
  double progress;           // 0..100 for playback, 100 for watched
  long long updatedAtMs;
  int runtimeMin;
  char title[128];
} MdbTrackLinha;

typedef struct {
  MdbIds ids;
  int season;                // -1 = whole show dropped
} MdbTrackDrop;

// Decodes /sync/watched JSON payload into `out` (up to `maxOut`).
// Handles movies[], shows[] (with nested seasons[].episodes[]), seasons[], episodes[].
// Returns 0 on success with *nOut written, -1 on mdblist_invalid_response.
int mdbtrack_decodificar_watched(const char *json, MdbTrackLinha *out, int maxOut, int *nOut);

// Decodes /sync/playback JSON array payload into `out` (up to `maxOut`).
// Returns 0 on success with *nOut written, -1 on mdblist_invalid_response.
int mdbtrack_decodificar_playback(const char *json, MdbTrackLinha *out, int maxOut, int *nOut);

// Decodes /sync/dropped (seasons=0) or /sync/seasons/dropped (seasons=1).
// Returns 0 on success with *nOut written, -1 on mdblist_invalid_response.
int mdbtrack_decodificar_dropped(const char *json, int seasons,
                                 MdbTrackDrop *out, int maxOut, int *nOut);

// Produces alias-sibling groups (T135, buildMdbShowIdSiblings) for every
// non-movie row with >=2 aliases into idirmaos under source "mdblist".
// Returns number of groups registered.
int mdbtrack_registrar_irmaos(const MdbTrackLinha *watched, int nWatched,
                              const MdbTrackLinha *playback, int nPlayback);

// 1 if (ids, season) is hidden by any dropped row (whole-show or matching season).
int mdbtrack_esta_oculto(const MdbIds *ids, int season,
                         const MdbTrackDrop *dropped, int nDropped);

// Filters playback rows according to projectMdbTracking: drops rows hidden by
// `dropped` and rows superseded by a watched row with same (type, ids, season,
// episode) and watched.updatedAtMs >= playback.updatedAtMs.
// Returns count written to `out` (up to `maxOut`).
int mdbtrack_projetar_playback(const MdbTrackLinha *watched, int nWatched,
                               const MdbTrackLinha *playback, int nPlayback,
                               const MdbTrackDrop *dropped, int nDropped,
                               MdbTrackLinha *out, int maxOut);

// Completion classification with MDBList's default 80% threshold (S256/D09).
void mdbtrack_classificar_progresso(double posSeg, double durSeg, int progressPct,
                                    int ehProviderPlayback,
                                    int *concluido, int *emAndamento);

// Scrobble min_progress: non-finite marker means absent; mirrors the
// reference's 80% minimum, eligible credits marker, truncation and clamp.
int mdbtrack_completion_threshold(double selected, double contentEnd);

// T077 guard (watchedItemsMdblistGuard): returns 1 to skip Supabase watched
// pull/push/delete iff MDBList is selected AND has a connected account.
int mdbtrack_deve_pular_supabase(int mdblistSelecionado, int mdblistConectado);

#endif
