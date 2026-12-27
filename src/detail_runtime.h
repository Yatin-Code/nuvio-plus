#ifndef NV_DETAIL_RUNTIME_H
#define NV_DETAIL_RUNTIME_H
#include <stdio.h>
#include <string.h>
#include <strings.h>

// Keep the Nuvio runtime separate from localized legacy and season labels.
static inline void detailRuntime(const char *raw, char *dst, size_t cap) {
  if (!dst || !cap) return;
  dst[0] = 0;
  if (!raw) return;
  const char *space = " \t\r\n";
  raw += strspn(raw, space);
  size_t len = strlen(raw);
  while (len && strchr(space, raw[len-1])) --len;
  if (!len || len >= 64) return;
  char buf[64];
  memcpy(buf, raw, len);
  buf[len] = 0;
  if (!strpbrk(buf, "0123456789")) { snprintf(dst, cap, "%s", buf); return; }
  const char *p = buf;
  int total = 0;
  for (int field=0; field<2; ++field) {
    if (*p < '0' || *p > '9') return;
    double value = 0;
    while (*p >= '0' && *p <= '9') {
      value = value * 10 + (*p++ - '0');
      if (value > 99999) return;
    }
    if (*p == '.') {
      ++p;
      if (*p < '0' || *p > '9') return;
      double scale = 0.1;
      while (*p >= '0' && *p <= '9') {
        value += (*p++ - '0') * scale;
        scale *= 0.1;
      }
    }
    p += strspn(p, space);
    if (!field && (*p == 'h' || *p == 'H' || *p == ':')) {
      total = (int)(value * 60 + 0.5);
      char unit = *p++;
      if (unit != ':') {
        if (!strncasecmp(p, "our", 3)) p += 3;
        else if (*p == 'r' || *p == 'R') ++p;
        if (*p == 's' || *p == 'S') ++p;
      }
      p += strspn(p, space);
      if (!*p && unit != ':') break;
      continue;
    }
    if (*p && strcasecmp(p,"m") && strcasecmp(p,"min") && strcasecmp(p,"mins") &&
        strcasecmp(p,"minute") && strcasecmp(p,"minutes") && strcasecmp(p,"perc") &&
        strcmp(p,"'") && strcmp(p,"’") && strcmp(p,"′")) return;
    total += (int)(value + 0.5);
    break;
  }
  if (total >= 60 && total % 60) snprintf(dst, cap, "%dh %dm", total/60, total%60);
  else if (total >= 60) snprintf(dst, cap, "%dh", total/60);
  else if (total) snprintf(dst, cap, "%dm", total);
}
#endif
