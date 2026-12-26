// Nuvio Plus 1.8.2 parity: playback error status mapping (JS playbackErrorStatus).
// The web test resolves HTTP status ranges, media error codes and redacted
// diagnostics; the native equivalent is fontesonda_causa (uMS errorText ->
// HTTP/REDE/FORMATO/NENHUMA) plus fontesonda_linha (host-only log line).
#include <stdio.h>
#include <string.h>
#include "fontesonda.h"

static int falhas;
#define OK(c) do { if (!(c)) { printf("FALHOU %d: %s\n", __LINE__, #c); falhas++; } } while (0)

static int causa(const char *t, int *h) { return fontesonda_causa(t, h); }

int main(void) {
  int h;
  char linha[512];

  // --- HTTP status extraction: the ranges the JS explanations cover ---
  // Auth/expired (401-410), removed (404), throttled (429), blocked
  // (400/403/405/416/451/499) and server-side (5xx) all stay HTTP-owned.
  // uMS encodes the HTTP status as 40000+status inside the 40400-40599
  // window (40403 -> 403, 40500 -> 500). Every explanation range stays
  // HTTP-owned.
  OK(causa("40401 server error:40401", &h) == FS_CAUSA_HTTP && h == 401);
  OK(causa("40403 server error:40403", &h) == FS_CAUSA_HTTP && h == 403);
  OK(causa("40404 server error:40404", &h) == FS_CAUSA_HTTP && h == 404);
  OK(causa("40410 server error:40410", &h) == FS_CAUSA_HTTP && h == 410);
  OK(causa("40429 server error:40429", &h) == FS_CAUSA_HTTP && h == 429);
  OK(causa("40416 server error:40416", &h) == FS_CAUSA_HTTP && h == 416);
  OK(causa("40500 server error:40500", &h) == FS_CAUSA_HTTP && h == 500);
  OK(causa("40503 server error:40503", &h) == FS_CAUSA_HTTP && h == 503);
  OK(causa("Response HTTP 401 Unauthorized", &h) == FS_CAUSA_HTTP && h == 401);
  OK(causa("Response HTTP 404 Not Found", &h) == FS_CAUSA_HTTP && h == 404);
  OK(causa("Response HTTP 429 Too Many Requests", &h) == FS_CAUSA_HTTP && h == 429);
  // Android Media3 player errors 2004-2006 carry the same HTTP signal.
  OK(causa("2004 player error:1", &h) == FS_CAUSA_HTTP && h == 0);
  OK(causa("2005 player error:1", &h) == FS_CAUSA_HTTP && h == 404);
  OK(causa("2006 player error:1", &h) == FS_CAUSA_HTTP && h == 403);

  // --- Connection problems are network-owned, never blamed on the title ---
  OK(causa("2002 player error:2", &h) == FS_CAUSA_REDE);
  OK(causa("2001 player error:2", &h) == FS_CAUSA_REDE);
  OK(causa("2000 player error:2", &h) == FS_CAUSA_REDE);
  OK(causa("2008 player error:2", &h) == FS_CAUSA_REDE);
  OK(causa("ConnectionFailed: connection refused", &h) == FS_CAUSA_REDE);
  OK(causa("socket timed out after 30s", &h) == FS_CAUSA_REDE);
  OK(causa("network is unreachable", &h) == FS_CAUSA_REDE);
  OK(causa("dns lookup failed", &h) == FS_CAUSA_REDE);

  // --- Codec/format failures are format-owned ---
  OK(causa("3003 player error:2", &h) == FS_CAUSA_FORMATO);
  OK(causa("4999 player error:2", &h) == FS_CAUSA_FORMATO);
  OK(causa("decoder: unsupported codec av1", &h) == FS_CAUSA_FORMATO);
  OK(causa("format not supported", &h) == FS_CAUSA_FORMATO);

  // --- Unknown / empty diagnostics fall back to the generic card ---
  // JS getStartupErrorMessage treats "Unknown error"/""/[object Object] as
  // "Playback failed to load" with empty details; native FS_CAUSA_NENHUMA is
  // the same neutral outcome (title "A fonte falhou.", no invented cause).
  OK(causa("Unknown error", &h) == FS_CAUSA_NENHUMA);
  OK(causa("[object Object]", &h) == FS_CAUSA_NENHUMA);
  OK(causa("Playing error", &h) == FS_CAUSA_NENHUMA);   // code 1001, benign
  OK(causa("", &h) == FS_CAUSA_NENHUMA && causa(NULL, &h) == FS_CAUSA_NENHUMA);
  // Out-of-range server codes must not be reclassified as an
  // HTTP failure: the 40400-40599 window is strict.
  OK(causa("40600 server error:40600", &h) == FS_CAUSA_NENHUMA);
  OK(causa("40399 server error:40399", &h) == FS_CAUSA_NENHUMA);
  h = -1;
  OK(causa("40404 server error:40404", NULL) == FS_CAUSA_HTTP && h == -1);

  // --- Diagnostics never leak URL credentials, path, query or fragment ---
  // fontesonda_linha must keep the
  // host only (JS playbackErrorStatus redacts the same fields).
  fontesonda_linha(linha, sizeof linha,
                   "https://user:secret@cdn.example.com:8443/path/file.mkv"
                   "?token=abc123&sig=zzz#frag", 404, 2,
                   "video/x-matroska", 1234);
  OK(strstr(linha, "cdn.example.com") != NULL);
  OK(strstr(linha, "user") == NULL && strstr(linha, "secret") == NULL);
  OK(strstr(linha, "token") == NULL && strstr(linha, "sig=") == NULL);
  OK(strstr(linha, "file.mkv") == NULL && strstr(linha, "frag") == NULL);
  OK(strstr(linha, "8443") == NULL);   // port stripped with the authority tail
  fontesonda_linha(linha, sizeof linha, NULL, -1, -1, NULL, 0);
  OK(strstr(linha, "host_final=-") != NULL);

  if (!falhas) puts("ok player182_errors");
  return falhas != 0;
}
