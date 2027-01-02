#include "seasonposters.h"
#include <string.h>
#include <stdio.h>

#define SP_MAX 24
static struct { long serie; int temporada; char url[256]; } sp[SP_MAX];
static int spN;
static unsigned short spRecente[SP_MAX];

// O padrao do accessRating do imdbnota: os INDICES andam na janela recente,
// o registro fica no slot dele. Um escritor (o fio do enriquecimento) e um
// leitor (o desenho) — sem trava, como as tabelas de nota.
void seasonposters_guarda(long serie, int temporada, const char *url) {
  int i, slot;
  if (serie <= 0 || temporada < 0 || !url || !url[0]) return;
  for (i = 0; i < spN; i++)
    if (sp[spRecente[i]].serie == serie && sp[spRecente[i]].temporada == temporada)
      break;
  if (i < spN) {
    slot = spRecente[i];
  } else {
    if (spN < SP_MAX) slot = spN++;
    else {
      slot = spRecente[SP_MAX - 1];   // o mais velho sai
      i = SP_MAX - 1;                 // e o deslize cabe na janela
    }
    sp[slot].serie = serie;
    sp[slot].temporada = temporada;
  }
  snprintf(sp[slot].url, sizeof sp[slot].url, "%s", url);
  if (i) memmove(spRecente + 1, spRecente, i * sizeof spRecente[0]);
  spRecente[0] = (unsigned short)slot;
}

int seasonposters_ler(long serie, int temporada, char *dst, size_t cap) {
  int i;
  if (serie <= 0 || !dst || !cap) return 0;
  dst[0] = 0;
  for (i = 0; i < spN; i++)
    if (sp[spRecente[i]].serie == serie && sp[spRecente[i]].temporada == temporada) {
      snprintf(dst, cap, "%s", sp[spRecente[i]].url);
      return dst[0] != 0;
    }
  return 0;
}

void seasonposters_esquecer(void) { spN = 0; }
