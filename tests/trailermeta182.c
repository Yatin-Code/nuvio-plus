#include "trailermeta.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  TrailerLista l;
  tmetaLer("{\"meta\":{\"trailers\":[{\"ytId\":\"dQw4w9WgXcQ\",\"name\":\"Official\"},{\"url\":\"https://cdn/t.m3u8\",\"title\":\"Direct\",\"thumbnail\":\"https://img/d.jpg\"}]}}",&l);
  assert(l.n == 2 && !strcmp(l.itens[0].nome,"Official") && !l.itens[0].url[0]);
  const TrailerMeta *d = tmetaDireto(&l);
  assert(d == &l.itens[1] && !strcmp(d->url,"https://cdn/t.m3u8") && !strcmp(d->nome,"Direct") && !strcmp(d->mini,"https://img/d.jpg"));
  tmetaLer("{\"trailerStreams\":[{\"title\":\"Trailer\",\"url\":\" https://cdn/t.mp4 \",\"thumbnail\":\"https://img/t.jpg\"}]}", &l);
  assert(l.n==1 && !strcmp(tmetaDireto(&l)->url,"https://cdn/t.mp4") && !strcmp(l.itens[0].nome,"Trailer"));
  tmetaLer("{\"trailers\":[\"dQw4w9WgXcQ\",{\"url\":\"magnet:?xt=urn:btih:abc\"},{\"url\":\"https://cdn/a\"}],\"trailerStreams\":[{\"url\":\"https://youtu.be/dQw4w9WgXcQ\",\"title\":\"Named by add-on\"},{\"url\":\"https://cdn/a\"}]}",&l);
  assert(l.n==2 && !strcmp(l.itens[0].nome,"Named by add-on"));
  tmetaLer("{\"trailers\":[{\"ytId\":\"dQw4w9WgXcQ\",\"name\":\"Teaser\"},{\"url\":\"https://cdn/a\",\"description\":\"Only text\"}],\"trailerStreams\":[{\"ytId\":\"dQw4w9WgXcQ\",\"title\":\"Other\"},{\"ytId\":\"dQw4w9WgXcQ\",\"description\":\"4K\\nDub\"},{\"url\":\"https://cdn/b\",\"title\":\"Final\",\"description\":\"Final\"},{\"url\":\"https://cdn/c\",\"name\":\"Clip\",\"description\":\"Behind the scenes\"}]}",&l);
  assert(l.n==4 && !strcmp(l.itens[0].nome,"Teaser") && !strcmp(l.itens[0].descricao,"4K\nDub"));
  assert(!strcmp(l.itens[1].nome,"Only text") && !l.itens[1].descricao[0] && !l.itens[2].descricao[0] && !strcmp(l.itens[3].descricao,"Behind the scenes"));
  tmetaLer("{\"trailerYtIds\":[\"abcdefghijk\",\"abcdefghijk\",\"ABCDEFGHIJK\"]}", &l);
  assert(l.n==2 && !tmetaDireto(&l) && !strcmp(l.itens[1].nome,"Trailer"));
  tmetaLer("{\"trailers\":[{\"url\":\"https://cdn/bad url\"},{\"url\":\"file:///x\"},{\"url\":\"https://\"}]}",&l);
  assert(!l.n);
  tmetaLer("{\"trailers\":[\"unterminated", &l); assert(!l.n);
  tmetaLer(NULL, &l); assert(!l.n);
  puts("PASS T027 native trailer metadata");
}
