#include "../src/registro.c"
#include <assert.h>
int main(void) {
  char block[8192];
  size_t offset = 0;
  for (int i=0;i<321;i++)
    offset += snprintf(block+offset,sizeof block-offset,"event-%03d\n",i);
  fatiar(block,0);
  assert(nLidas==321 && nLin==300);
  assert(!strcmp(lin[0].t,"event-021") && !strcmp(lin[nLin-1].t,"event-320"));
  strcpy(block,"partial\nnew\n");
  fatiar(block,1);
  assert(nLin==1 && !strcmp(lin[0].t,"new"));
  return 0;
}
