#define NUVIO_TRAILER_TEST
#include "../src/extras.c"
#include <assert.h>
static int calls, mode;
static const char *locale = "hu-HU";
const char *desc_tmdb_idioma(void) { return locale; }
char *rede_baixar(const char *url, int timeout) {
  assert(timeout==4);
  ++calls;
  if (calls==1) {
    assert(strstr(url,"/movie/550?"));
    if (mode==3) return NULL;
    if (mode==2) return strdup("{\"videos\":{\"results\":[{\"site\":\"YouTube\",\"type\":\"Trailer\",\"key\":\"AbC_123-xYz\"}]}}");
    return strdup("{\"videos\":{\"results\":[]}}");
  }
  assert(calls==2 && strstr(url,"/movie/550/videos?") && strstr(url,"language=en-US"));
  if (mode==1 || mode==3) return NULL;
  return strdup("{\"results\":[{\"site\":\"YouTube\",\"type\":\"Trailer\",\"key\":\"SecondValid\"}]}");
}
int main(void) {
  HeroTrailer out[EX_TRAILER_MAX];
  int n = buscarHeroTmdb(0,550,"fixture",out);
  assert(n==1 && calls==2 && !strcmp(out[0].yt,"SecondValid"));
  calls=0; mode=1;
  assert(!buscarHeroTmdb(0,550,"fixture",out) && calls==2);
  calls=0; mode=2;
  assert(buscarHeroTmdb(0,550,"fixture",out)==1 && calls==1 && !strcmp(out[0].yt,"AbC_123-xYz"));
  calls=0; mode=3;
  assert(!buscarHeroTmdb(0,550,"fixture",out) && calls==2);
  calls=0; mode=0; locale="en-US";
  assert(!buscarHeroTmdb(0,550,"fixture",out) && calls==1);
  puts("hero_tmdb_fallback: ok");
}
