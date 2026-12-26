#ifndef NV_TRAILER_BARS_H
#define NV_TRAILER_BARS_H
#include <stddef.h>
#include <stdint.h>

/* RGBA8, tightly packed. Negative means the frame gives no usable sample. */
static inline int nv_dark_row(const uint8_t *p, size_t w) {
  size_t bright = 0, limit = (size_t)(w * 0.03);
  for (size_t x=0; x<w; ++x,p+=4)
    if (299*p[0]+587*p[1]+114*p[2] >= 41000 && ++bright > limit) return 0;
  return 1;
}
static inline double nv_trailer_bar(const uint8_t *rgba, size_t bytes, size_t w, size_t h) {
  if (!rgba || !w || !h || w > bytes/4/h) return -1;
  size_t top=0, bottom=0;
  while (top<h && nv_dark_row(rgba+4*w*top,w)) ++top;
  if (top==h) return -1;
  while (bottom<h && nv_dark_row(rgba+4*w*(h-1-bottom),w)) ++bottom;
  double bar = (double)(top<bottom ? top : bottom)/h;
  return bar>0.2 ? -1 : bar<0.03 ? 0 : bar+0.01;
}
static inline double nv_trailer_zoom(const double *bars, size_t count) {
  double a=1,b=1;
  if (!bars) return 1;
  for (size_t i=0; i<count; ++i) {
    double v=bars[i];
    if (!(v>=0 && v<=0.211)) continue;
    if (v<a) { b=a; a=v; }
    else if (v<b) b=v;
  }
  return b==1 || b-a>0.015 ? 1 : 1/(1-2*a);
}
#endif
