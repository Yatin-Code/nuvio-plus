#ifndef NV_DISCOVER_EXTRAS_H
#define NV_DISCOVER_EXTRAS_H
#include "js.h"
#include <string.h>
#include <strings.h>

// Discover envia apenas genre e skip. A Home e a Busca tem regras proprias.
static inline int discover_extra_incompativel(const char *p, const char *f) {
  const char *ws = " \t\n\r\f\v";
  for (const char *e = js_array(p, f, "extra"); e && e < f; e = js_prox(js_fim(e))) {
    if (*e != '{') continue;
    const char *fim = js_fim(e);
    char req[16] = "", nome[64] = "";
    if (!fim || fim > f) break;
    if (!js_bruto(e, fim, "isRequired", req, sizeof req) || strcmp(req, "true")) continue;
    js_texto_raiz_em(e, fim, "name", nome, sizeof nome);
    char *s = nome + strspn(nome, ws);
    size_t n = strlen(s);
    while (n && strchr(ws, s[n-1])) s[--n] = 0;
    if (strcasecmp(s, "genre") && strcasecmp(s, "skip")) return 1;
  }
  return 0;
}
#endif
