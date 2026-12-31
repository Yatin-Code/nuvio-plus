// MDBList v2 tracking mutation actions (T135, T136, D09, S055, S059).
// Mirrors mdbListTracking.js clearProgress, rate, and writeHistory:
// - POST /scrobble/clear (accepts 2xx {action:"clear", deleted:bool} or 404)
// - POST /sync/ratings or /sync/ratings/remove with mdbRatingFailures check
// - POST /sync/watched?report_added=true or /sync/watched/remove in batches
//   of 100 decoded by mdbrecibo_decodificar
#ifndef NV_MDBLISTACOES_H
#define NV_MDBLISTACOES_H

#include "mdblistauth.h"
#include "mdbrecibo.h"
#include "mdbtrack.h"

// Clear playback resume point for a movie or episode (season < 0 clears all
// matching episodes for the show). Returns 0 ok, -1 on HTTP/receipt failure.
int mdblistacoes_limpar_progresso(const MbaEscopo *escopo, const MdbIds *ids,
                                  int season, int episode);

// Submit or remove a rating (rating <= 0 removes).
// Returns 1 accepted, 0 rejected by server not_found/errors (invalidates
// ratings bucket), -1 on invalid input or transport/HTTP failure.
int mdblistacoes_avaliar(const MbaEscopo *escopo, MdbTrackTipo tipo,
                         const MdbIds *ids, int season, int episode,
                         long epTmdb, long epTvdb, double rating,
                         const char *ratedAt);

// Add or remove watched history rows in batches of 100, validating every
// receipt through mdbrecibo_decodificar.
// Returns 0 complete, -2 partial (confirmed rows applied, bucket invalidated),
// -1 on invalid input, transport/HTTP failure, or invalid receipt.
int mdblistacoes_historico(const MbaEscopo *escopo, const MdbAlvo *alvos,
                           int nAlvos, int remove, long long agoraMs);

#endif
