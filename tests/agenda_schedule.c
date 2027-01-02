// T139: summary and calendar must agree on which episode comes next.
#include "../src/agenda.c"
#include <assert.h>

static int t107Perfil = 1;
static char *t107Agenda[3], *t107Lemb[3];
static int t107Slot(const char *nome, char ***arr) {
  int p = 1;
  if (strstr(nome, "-p2")) p = 2;
  *arr = strstr(nome, "lembretes") ? t107Lemb : t107Agenda;
  return p;
}
int perfis_ativo(void) { return t107Perfil; }
char *dados_ler(const char *nome) {
  char **arr; int p = t107Slot(nome, &arr);
  return arr[p] ? strdup(arr[p]) : NULL;
}
int dados_gravar_leve(const char *nome, const char *txt) {
  char **arr; int p = t107Slot(nome, &arr);
  free(arr[p]); arr[p] = strdup(txt ? txt : "");
  return arr[p] != NULL;
}
int dados_gravar(const char *nome, const char *txt) { return dados_gravar_leve(nome, txt); }
int dados_apagar(const char *nome) {
  char **arr; int p = t107Slot(nome, &arr);
  free(arr[p]); arr[p] = NULL;
  return 1;
}

int main(void) {
  // T012: saved premieres can precede season metadata. Server IDs are private.
  CatItem ci = {.tipo = "series", .imdb = "srv1:connection:item"};
  assert(!ehSerieCat(&ci));
  strcpy(ci.imdb, "  SrV:connection:item");
  ci.nTemporadas = 2;
  assert(!ehSerieCat(&ci));
  ci.nTemporadas = 0;
  strcpy(ci.imdb, "srvx:123");
  assert(ehSerieCat(&ci));
  strcpy(ci.imdb, "kitsu:500");
  const char *types[] = {"series", " TV ", "show", "TvShow", "anime"};
  for (int i = 0; i < 5; i++) {
    strcpy(ci.tipo, types[i]);
    assert(ehSerieCat(&ci));
  }
  strcpy(ci.tipo, "movie");
  assert(!ehSerieCat(&ci));
  AgBusca b = {0};
  AgEp eps[6];
  const char *body = "{\"meta\":{\"name\":\"Show\",\"videos\":["
    "{\"id\":\"tt1:0:1\",\"season\":0,\"episode\":1,\"released\":\"2026-01-01\"},"
    "{\"id\":\"bad\",\"season\":1,\"episode\":0,\"number\":9,\"released\":\"2026-01-02\"},"
    "{\"id\":\"tt1:1:1\",\"season\":1,\"number\":1,\"title\":\"Pilot\",\"released\":\"2026-01-03\"},"
    "{\"id\":\"tt1:1:2\",\"season\":1,\"episode\":2,\"name\":\"Next\"},"
    "{\"id\":\"tt1:1:3\",\"season\":1,\"episode\":3,\"released\":\"2026-01-04\"}]}}";
  assert(cinemetaLer(&b, body, "2026-01-01"));
  assert(b.temp == 1 && b.ep == 1 && !strcmp(b.nomeEp, "Pilot"));
  assert(lerVideos(body, eps, 6) == 2);
  assert(eps[0].episodio == 1 && eps[1].episodio == 3);
  assert(!strcmp(eps[0].data, b.dataProx));

  // T107: corrupt disk cache/reminders ignore garbage lines, sanitize dates,
  // isolate per profile, and recover cleanly on next write.
  t107Perfil = 1;
  t107Agenda[1] = strdup(
    "{not json\n"
    "garbage without tabs\n"
    "tt1111111\tValid Show\t\t99\t1\t1\tEp1\t2026-12-01\t\t10\n"
    "tt2222222\tBad Date Show\t\t1\t2\t3\tPilot\tnot-a-date\tbad-last\t12\n"
    "tt3333333\tGood Show\tp.jpg\t1\t1\t2\tSecond\t2026-12-10\t2026-12-03\t15\n");
  t107Lemb[1] = strdup(
    "{broken\n"
    "tt4444444\tnot-iso\t0\talso-bad\t0\t0\t0\tTitle\t\n"
    "tt5555555\t2026-12-15\t0\t2026-12-01\t0\t0\t0\tGood\tp.jpg\n");
  t107Agenda[2] = strdup("tt9999999\tP2 Show\t\t1\t1\t1\tOne\t2026-12-20\t\t5\n");
  perfilCarregado = -1;
  agenda_iniciar();
  assert(nCache == 2);
  assert(!strcmp(cache[0].imdb, "tt2222222") && cache[0].dataProx[0] == 0 && cache[0].dataUlt[0] == 0);
  assert(!strcmp(cache[1].imdb, "tt3333333") && !strcmp(cache[1].dataProx, "2026-12-10"));
  assert(nLembretes == 2);
  assert(!strcmp(lembretes[0].imdb, "tt4444444") && lembretes[0].data[0] == 0 && lembretes[0].desde[0] == 0);
  assert(!strcmp(lembretes[1].imdb, "tt5555555") && !strcmp(lembretes[1].data, "2026-12-15"));
  // Next write drops garbage and survives reload.
  cacheSujo = 1;
  gravarCache();
  assert(!strstr(t107Agenda[1], "not json") && strstr(t107Agenda[1], "tt3333333"));
  // Profile isolation: profile 2 reads only its own row.
  t107Perfil = 2;
  agenda_iniciar();
  assert(nCache == 1 && !strcmp(cache[0].imdb, "tt9999999"));
  free(t107Agenda[1]); free(t107Agenda[2]); free(t107Lemb[1]);

  // T104: ehIso rejects impossible calendar dates and clock times while
  // accepting leap days, offsets, and fractional seconds.
  assert(ehIso("2026-12-03"));
  assert(ehIso("2024-02-29"));
  assert(ehIso("2000-02-29"));
  assert(ehIso("2026-12-01T23:30:00-05:00"));
  assert(ehIso("2026-11-30T10:00:00.123456+00:00"));
  assert(!ehIso("not a date"));
  assert(!ehIso("2026-02-30"));
  assert(!ehIso("2025-02-29"));
  assert(!ehIso("1900-02-29"));
  assert(!ehIso("2026-04-31"));
  assert(!ehIso("2026-13-01"));
  assert(!ehIso("2026-00-10"));
  assert(!ehIso("2026-12-01T25:00:00Z"));
  assert(!ehIso("2026-12-01T12:60:00Z"));
  assert(!ehIso("2026-12-01T12:00:60Z"));
  return 0;
}
