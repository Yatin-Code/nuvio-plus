// Offline add-on fallback. No configured ratings provider.
#include "../src/descoberta.c"
#include <assert.h>
int main(void) {
  CatEp eps[4];
  const char *body = "{\"videos\":["
    "{\"season\":1,\"episode\":1,\"imdbRating\":99,\"rating\":8.9},"
    "{\"season\":1,\"episode\":2,\"imdbRating\":\"8.1\",\"rating\":7.5},"
    "{\"season\":1,\"episode\":3,\"imdbRating\":11,\"rating\":-1},"
    "{\"season\":1,\"episode\":4,\"rating\":\"7.6\"}]}";
  assert(parsearEpisodios(body, eps, 4) == 4);
  assert(eps[0].notaImdb == 89);
  assert(eps[1].notaImdb == 81);
  assert(eps[2].notaImdb == 0);
  assert(eps[3].notaImdb == 76);
  return 0;
}
int ajustes_idioma(void) { return 0; }
const char *i18n(const char *s)         { return s; }
const char *idioma_mes_data(int mes, const char *nomePt) { (void)mes; return nomePt; }
