// T045: decoded HLS text only. No server or video backend.
#include "../src/proxyts.c"
#include <assert.h>
int ajustes_livetv_resolucao(void) { return 0; }
int main(void) {
  static PxLista l;
  const char *base = "https://cdn.example/a/b.m3u8";
  assert(pxLer(" \xef\xbb\xbf#EXTM3U\r#EXT-X-STREAM-INF:BANDWIDTH=1\r"
               "  https://video.example/4k.m3u8?token=x%2Fy\t\r", base, &l));
  assert(l.mestre && l.n == 1 && !strcmp(l.uri[0], "https://video.example/4k.m3u8?token=x%2Fy"));
  assert(pxLer("#EXTM3U\r\n \t \n\tpart.ts \n", base, &l));
  assert(l.n == 1 && !strcmp(l.uri[0], "https://cdn.example/a/part.ts"));
  assert(!pxLer("\xef\xbb", base, &l));
  assert(!pxLer(" \n<html>#EXTM3U\npart.ts", base, &l));
  assert(!pxLer(NULL, base, &l));
  const char probe[8] = " #EXTM3U";
  assert(pxInicioLista(probe, 8) == probe + 1);
  assert(!pxInicioLista(probe, 7));
  assert(!pxInicioLista(probe, -1));
  puts("proxyts_playlist: ok");
}
