#ifndef NV_TMDB_ART_H
#define NV_TMDB_ART_H
#include <string.h>
#include <strings.h>

/* Keep unrelated hosts and query strings intact. Never truncate a URL. */
static inline void nv_tmdb_art(char *url, size_t capacity, int landscape) {
  static const char prefix[] = "//image.tmdb.org/t/p/";
  char *p = url;
  if (!strncasecmp(p,"https:",6)) p+=6;
  else if (!strncasecmp(p,"http:",5)) p+=5;
  if (strncasecmp(p,prefix,sizeof prefix-1)) return;
  p+=sizeof prefix-1;
  size_t from;
  if (!strncasecmp(p,"original/",9)) from=8;
  else if (landscape && !strncasecmp(p,"w780/",5)) from=4;
  else return;
  const char *size=landscape ? "w1280" : "w500";
  size_t to=strlen(size), tail=strlen(p+from)+1;
  if ((size_t)(p-url)+to+tail>capacity) return;
  memmove(p+to,p+from,tail);
  memcpy(p,size,to);
}
#endif
