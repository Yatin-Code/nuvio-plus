#include "imdbnota.h"
#include "idbase.h"
#include <pthread.h>
#include <string.h>
#define IMDBNOTA_MAX 256
static struct { char identity[96]; int rating; } ratings[IMDBNOTA_MAX];
static unsigned ratingCount;
static unsigned short recent[IMDBNOTA_MAX];
static pthread_mutex_t ratingLock = PTHREAD_MUTEX_INITIALIZER;
static int keyFor(const char *identity, char key[72]) {
  size_t n = idbase_len(identity);
  if (!n || n >= 72) return 0;
  idbase_copiar(identity,key,72);
  return 1;
}
// Caller holds ratingLock. Move only slot indices, newest first.
// Zero means lookup only. A miss must not evict a verified rating.
static int accessRating(const char *key, int value) {
  unsigned pos, slot;
  for (pos = 0; pos < ratingCount; ++pos)
    if (!strcmp(ratings[recent[pos]].identity, key)) break;
  if (pos < ratingCount) {
    slot = recent[pos];
  } else {
    if (!value) return 0;
    if (ratingCount < IMDBNOTA_MAX) slot = ratingCount++;
    else slot = recent[--pos];
    memcpy(ratings[slot].identity, key, strlen(key) + 1);
  }
  if (value) ratings[slot].rating = value;
  if (pos) memmove(recent + 1, recent, pos * sizeof recent[0]);
  recent[0] = slot;
  return ratings[slot].rating;
}

void imdbnota_publicar(const char *identity, int rating) {
  char key[72];
  if (rating <= 0 || rating > 100 || !keyFor(identity,key)) return;
  pthread_mutex_lock(&ratingLock);
  accessRating(key, rating);
  pthread_mutex_unlock(&ratingLock);
}
int imdbnota_obter(const char *identity, int catalogRating, int series) {
  char base[72], key[96]; int rating=0;
  if (!keyFor(identity,base)) return 0;
  snprintf(key,sizeof key,"%s%s",base,!strncmp(base,"tmdb:",5) ? (series ? "|tv" : "|movie") : "");
  pthread_mutex_lock(&ratingLock);
  rating = accessRating(key, 0);
  pthread_mutex_unlock(&ratingLock);
  if (rating) return rating;
  return strncmp(key,"tmdb:",5) && catalogRating>0 && catalogRating<=100 ? catalogRating : 0;
}

void imdbnota_alias_tmdb(const char *imdb, long tmdb, int series) {
  char key[96]; int rating;
  if (tmdb<=0 || !idbase_e_imdb(imdb)) return;
  rating=imdbnota_obter(imdb,0,series);
  if (!rating) return;
  snprintf(key,sizeof key,"tmdb:%ld|%s",tmdb,series ? "tv" : "movie");
  pthread_mutex_lock(&ratingLock);
  accessRating(key, rating);
  pthread_mutex_unlock(&ratingLock);
}
