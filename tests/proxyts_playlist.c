// T045: decoded HLS text only. No server or video backend.
#include "../src/proxyts.c"
#include <assert.h>
int ajustes_livetv_resolucao(void) { return 0; }
// T043: both download paths can return an HTTP error with or without a body.
static int status, calls;
static char *fixture(long *n) {
  const char *body = "#EXTM3U\npart.ts\n";
  *n = status && status != 426 ? (long)strlen(body) : 0;
  return *n ? strdup(body) : NULL;
}
char *rede_baixar_trecho_st(const char *url, int seconds, long long start, long long end,
                            long *n, int *st, int *err, char *final, unsigned cap) {
  calls++;
  *st = status;
  if (status == 503 && calls == 1) status = 426;
  return fixture(n);
}
char *rede_baixar_bin_medido_controle(const char *url, int seconds, const char *const *headers,
                                     const RedeControle *ctl, long *n, RedeMedida *md) {
  assert(headers && headers[0]);
  md->status = status;
  return fixture(n);
}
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
  const int codes[] = {400,401,403,404,410,426,0,302,402,416,425,428,500,503,200,206};
  char final[256];
  for (int h = 0; h < 2; h++) {
    for (size_t i = 0; i < sizeof codes / sizeof *codes; i++) {
      status = codes[i];
      int result = pxPlaylist(base, h ? "Accept: */*" : NULL, &l, final, sizeof final);
      assert(result == (i < 6 ? -1 : codes[i] == 200 || codes[i] == 206));
    }
  }
  PxConexao client = {0};
  client.sessao = atomic_load(&sessaoAtual);
  status = 426;
  calls = 0;
  pxHls(&client, base, NULL);
  assert(calls == 1);
  status = 503;
  calls = 0;
  pxHls(&client, base, NULL);
  assert(calls == 2);
  // A long signed source must reach the player with a complete response.
  int pair[2];
  assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
  client.s = pair[0];
  memset(client.fonte, 'a', sizeof client.fonte);
  memcpy(client.fonte, "https://example.invalid/", 24);
  client.fonte[sizeof client.fonte - 1] = 0;
  pxRedirecionar(&client);
  close(pair[0]);
  char reply[sizeof client.fonte + 128] = {0};
  ssize_t got = recv(pair[1], reply, sizeof reply - 1, MSG_WAITALL);
  close(pair[1]);
  assert(got > 4 && strstr(reply, client.fonte) && !strcmp(reply + got - 4, "\r\n\r\n"));
  assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
  client.s = pair[0];
  strcpy(client.fonte, "https://example.invalid/a\r\nb");
  pxRedirecionar(&client);
  close(pair[0]);
  assert(recv(pair[1], reply, sizeof reply, 0) == 0);
  close(pair[1]);
  puts("proxyts_playlist: ok");
}
