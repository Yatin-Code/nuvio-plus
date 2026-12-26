#define NV_TPK_NUVIO_HOME
#include "../src/tmdb_browse_router.c"
#include <assert.h>
const char *desc_chave_tmdb(void) { return "test"; }
const char *desc_tmdb_idioma(void) { return "en"; }
const char *i18n(const char *s) { return s; }
static int headers, rails;
char *rede_baixar(const char *url, int seconds) {
  if (strstr(url,"/company/8?")) {
    headers++;
    assert(seconds == 60);
  } else {
    assert(strstr(url,"/discover/"));
    rails++;
  }
  return NULL;
}
int main(void) {
  strcpy(pars.tipoEntidade,"company");
  strcpy(pars.idEntidade,"8");
  strcpy(pars.nome,"Fixture");
  buscar(NULL);
  assert(headers==1 && rails && prontoFlag && !strcmp(cabPronto.nome,"Fixture"));
  puts("tmdb_deadline: ok");
}
