// MDBList v2 scrobble client (T135, T136, S256).
// Mirrors mdbListTracking.js scrobble/scrobbleBody/receipt validation:
// - computes min_progress via mdbtrack_completion_threshold(selected, contentEnd)
// - posts JSON with app_name/app_version and floored 2-decimal progress
// - accepts HTTP 409 only on stop as already-recorded scrobble
// - validates receipt action, percentage, parent IDs and episode coordinates
// - updates or invalidates the scoped mdblistciclo snapshot safely
#ifndef NV_MDBLISTSCROBBLE_H
#define NV_MDBLISTSCROBBLE_H

#include "mdblistauth.h"
#include "mdbtrack.h"
#include <stddef.h>

typedef enum {
  MDBSCR_START = 0,
  MDBSCR_PAUSE = 1,
  MDBSCR_STOP = 2
} MdbScrAcao;

typedef struct {
  MdbTrackTipo tipo;        // MDBT_MOVIE or MDBT_EPISODE
  MdbIds ids;
  int season;               // -1 for movie
  int episode;              // -1 for movie
  double progressPercent;   // finite playback percentage
  double contentEndPercent; // NAN when no eligible credits marker
} MdbScrAlvo;

typedef struct {
  int skip;                 // 1 when receipt action == "skip" (no mutation)
  int watched;              // 1 when receipt counts as completed
  double progress;          // validated 0..100
  long long updatedAtMs;    // receipt timestamp or fallbackMs
  MdbIds mergedIds;         // receipt IDs merged over target IDs
} MdbScrResultado;

// Build JSON body matching scrobbleBody + SCROBBLE_APP. Returns 1 ok, 0 invalid/OOM.
int mdblistscrobble_corpo(const MdbScrAlvo *alvo, const char *appVersion,
                          char *out, size_t cap);

// Validate HTTP status and JSON receipt. Returns 0 ok (out filled), -1 invalid.
int mdblistscrobble_validar_recibo(const char *json, int status, MdbScrAcao acao,
                                   const MdbScrAlvo *alvo, int minProgress,
                                   long long fallbackMs, MdbScrResultado *out);

// Synchronous scoped scrobble: POSTs /v2/scrobble/<action>?min_progress=<n>,
// validates receipt, and updates or invalidates mdblistciclo snapshot.
// Returns 0 ok (including "skip"), -1 on transport/HTTP/receipt failure.
int mdblistscrobble_enviar(const MbaEscopo *escopo, MdbScrAcao acao,
                           const MdbScrAlvo *alvo, double selectedThreshold,
                           long long fallbackMs, MdbScrResultado *out);

// Non-blocking player entry point (SCR_EV_* values from traktscrobble.h).
// Deduplicates repeated START events for the same scope+id. Returns 1 queued, 0 skipped.
int mdblistscrobble_evento(int evento, const char *id, double posSeg, double durSeg,
                           double contentEndPercent);

// 1 when the background scrobble queue has no pending or in-flight work.
int mdblistscrobble_ocioso(void);

#endif
