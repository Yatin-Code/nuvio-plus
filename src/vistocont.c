#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "vistocont.h"

// So corta ":temp:ep" numerico. O prefixo "tmdb:" faz parte do id.
static size_t tamanhoBase(const char *id) {
  size_t len = strlen(id), pos = len;
  for (int campo = 0; campo < 2; campo++) {
    size_t fim = pos;
    while (pos && id[pos - 1] >= '0' && id[pos - 1] <= '9') pos--;
    if (pos == fim || pos <= 1 || id[pos - 1] != ':') return len;
    pos--;
  }
  if (pos == 4 && !strncasecmp(id, "tmdb:", 5)) return len;
  return pos;
}

// Aceita o alias imdb: apenas quando o restante e um IMDb numerico.
static int imdbNumerico(const char *id, size_t n) {
  return n > 2 && !strncasecmp(id, "tt", 2) &&
         strspn(id + 2, "0123456789") == n - 2;
}

static int mesmoId(const char *a, const char *b) {
  if (!a || !b || !a[0] || !b[0]) return 0;
  size_t la = tamanhoBase(a), lb = tamanhoBase(b);
  if (la > 5 && (a[0] == 'i' || a[0] == 'I') && !strncasecmp(a, "imdb:", 5) && imdbNumerico(a + 5, la - 5)) {
    a += 5;
    la -= 5;
  }
  if (lb > 5 && (b[0] == 'i' || b[0] == 'I') && !strncasecmp(b, "imdb:", 5) && imdbNumerico(b + 5, lb - 5)) {
    b += 5;
    lb -= 5;
  }
  if (la != lb) return 0;
  if (!strncmp(a, b, la)) return 1;
  // Identificadores opacos de add-ons podem distinguir maiusculas.
  return (imdbNumerico(a, la) || (la > 5 && !strncasecmp(a, "tmdb:", 5))) &&
         !strncasecmp(a, b, la);
}

static int mesmoTipo(const char *a, const char *b) {
  return !strcmp(a ? a : "movie", b ? b : "movie");
}

int vistocont_contar(const VcEntrada *e, int n, int *vistos) {
  int i, j, m = 0, v = 0;
  int *grupo, *visto;
  if (vistos) *vistos = 0;
  if (!e || n <= 0) return 0;
  grupo = malloc((size_t)n * sizeof *grupo);
  visto = calloc((size_t)n, sizeof *visto);
  if (!grupo || !visto) { free(grupo); free(visto); return 0; }
  // grupo[i] = indice da primeira entrada do mesmo titulo. O titulo pode ligar
  // por imdb numa entrada e por tmdb noutra, entao a ligacao e transitiva.
  for (i = 0; i < n; i++) {
    grupo[i] = i;
    for (j = 0; j < i; j++) {
      if (!mesmoTipo(e[i].tipo, e[j].tipo)) continue;
      if (mesmoId(e[i].imdb, e[j].imdb) ||
          (e[i].tmdb && e[i].tmdb == e[j].tmdb)) {
        int a = i, b = j;
        while (grupo[a] != a) a = grupo[a];
        while (grupo[b] != b) b = grupo[b];
        grupo[a] = b;
      }
    }
  }
  for (i = 0; i < n; i++) {
    j = i;
    while (grupo[j] != j) j = grupo[j];
    if (e[i].visto) visto[j] = 1;
  }
  for (i = 0; i < n; i++)
    if (grupo[i] == i) { m++; v += visto[i]; }
  free(grupo);
  free(visto);
  if (vistos) *vistos = v;
  return m;
}

int vistocont_pct(int vistos, int total) {
  if (total <= 0 || vistos <= 0) return 0;
  if (vistos >= total) return 100;
  return vistos * 100 / total;
}
