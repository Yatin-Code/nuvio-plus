#include "../src/descoberta.c"
#include <assert.h>
int main(void) {
  CatItem a = {.imdb = "tt001", .tipo = "movie"}, b = {.imdb = "tt002", .tipo = "movie"};
  TrailerMeta x = {.url = "https://cdn/t.mp4"}, y = {.url = "https://cdn/b.mp4"}, out;
  NvPerfilSessao s = nv_perfil_sessao_ler();
  publicarDireto(&a, s, &x);
  publicarDireto(&b, s, &y);
  assert(desc_trailer_direto("tt001","movie",&out) && !strcmp(out.url,x.url));
  assert(!desc_trailer_direto("tt001","series",&out));
  publicarDireto(&a, s+1, &x);
  assert(!desc_trailer_direto("tt001","movie",&out));
  publicarDireto(&b, s, NULL);
  assert(!desc_trailer_direto("tt002","movie",&out));
  puts("PASS T027 publication, neighbor prefetch, type and session isolation");
}
