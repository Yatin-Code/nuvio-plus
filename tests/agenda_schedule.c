// T139: summary and calendar must agree on which episode comes next.
#include "../src/agenda.c"
#include <assert.h>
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
  return 0;
}
