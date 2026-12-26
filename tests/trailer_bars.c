#include "trailer_bars.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  uint8_t frame[120*64*4] = {0};
  assert(nv_trailer_bar(frame,sizeof frame-1,64,120)<0);
  assert(nv_trailer_bar(frame,sizeof frame,SIZE_MAX,120)<0);
  int top, bottom, dots, gray;
  while (scanf("%d%d%d%d",&top,&bottom,&dots,&gray)==4) {
    assert(dots>=0 && dots<=64);
    memset(frame,gray,sizeof frame);
    for (int y=0;y<120;y++)
      memset(frame+256*y,150,y>=top && y<120-bottom ? 256 : 4*dots);
    double v=nv_trailer_bar(frame,sizeof frame,64,120);
    double bars[]={v,0.11,0.2};
    printf("%.17g %.17g\n",v,nv_trailer_zoom(bars,3));
  }
}
