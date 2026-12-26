#include "../src/descoberta.c"
#include <assert.h>
static int enabled = 1;
int ajustes_ocultar_nao_lancados(void) { return enabled; }
static void check(int source, const char *json, const char *year, int hidden) {
  CatItem it = {0};
  strcpy(it.tipo, "movie");
  strcpy(it.meta, year);
  int result = descOcultaNaoLancado(&it,json,json+strlen(json),source);
  if (result != hidden) fprintf(stderr,"wrong release decision: %s\n",json);
  assert(result == hidden);
}
int main(void) {
  const long long now = 1781524800000LL;
  CatItem it = {0};
  strcpy(it.tipo,"series");
  strcpy(it.meta,"2026");
  assert(descReleaseHidden(&it,"{\"released\":\"2026-12-25T00:00:00Z\"}",NULL,0,now));
  assert(descReleaseHidden(&it,"{\"releaseInfo\":\"2026-12-25\"}",NULL,0,now));
  assert(descReleaseHidden(&it,"{\"show\":{\"first_aired\":\"2026-06-15T17:30:00.001+05:30\"}}",NULL,2,now));
  assert(!descReleaseHidden(&it,"{\"release_date\":\"2026-06-15\"}",NULL,1,now));
  assert(!descReleaseHidden(&it,"{\"released\":\"2026-06-15T07:00:00-05:00\"}",NULL,0,now));
  assert(descReleaseHidden(&it,"{\"released\":\"2026-06-15T14:00\"}",NULL,0,now) ==
         !strcmp(getenv("TZ"),"UTC"));
  strcpy(it.meta,"2099");
  assert(!descReleaseHidden(&it,"{\"released\":\"2020-03-04\"}",NULL,0,now));
  assert(descReleaseHidden(&it,"{\"released\":\"TBD\"}",NULL,0,now));
  check(0,"{\"released\":\"2099-11-15\"}","",1);
  check(0,"{}","",0);
  check(1,"{}","",1);
  check(2,"{\"movie\":{}}","",1);
  check(2,"{\"movie\":{\"released\":\"2099-11-15\"}}","2020",1);
  check(1,"{\"first_air_date\":\"2020-05-01\"}","2020",0);
  enabled=0;
  check(1,"{}","",0);
  check(0,"{\"released\":\"2099-11-15\"}","2099",0);
  puts("release_filter: ok");
}
