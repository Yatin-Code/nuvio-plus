#include "../src/tex_cache.c"
#include <assert.h>

int main(void) {
  assert(!caminhoLocal(" HTTP://I.IMGUR.COM/a.png "));
  assert(!caminhoLocal("hTTps://image.tmdb.org/A.jpg"));
  assert(!caminhoLocal("http://127.0.0.1:2710/image-proxy?url=x"));
  assert(caminhoLocal("art/icon.png"));
  assert(caminhoLocal("ftp://i.imgur.com/a.png"));
  assert(caminhoLocal("not a url"));
  assert(caminhoLocal(""));
  char buf[64];
  assert(!strcmp(urlRedeArte(" HTTP://I.IMGUR.COM/a.png ", buf, sizeof buf),
                 "http://I.IMGUR.COM/a.png"));
  assert(!strcmp(urlRedeArte("\thTtPs://Host/A%20b?Sig=XyZ\r\n", buf, sizeof buf),
                 "https://Host/A%20b?Sig=XyZ"));
  assert(!urlRedeArte("http://x", buf, 8));
  assert(urlRedeArte("http://x", buf, 9));
  assert(!urlRedeArte("art/image.png", buf, sizeof buf));
  return 0;
}
