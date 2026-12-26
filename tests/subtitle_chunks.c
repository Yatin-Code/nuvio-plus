#include "legextras.h"
#include <stdio.h>
int main(void) {
  unsigned char first[LEGEXTRAS_BLOCO],last[LEGEXTRAS_BLOCO];
  unsigned size, seed;
  while (scanf("%u%u",&size,&seed)==2) {
    for (unsigned i=0;i<LEGEXTRAS_BLOCO;i++) {
      first[i]=(unsigned char)(i*31u+seed);
      last[i]=(unsigned char)((size-LEGEXTRAS_BLOCO+i)*31u+seed);
    }
    char out[17];
    puts(legextras_hash(first,sizeof first,last,sizeof last,size,out)?out:"none");
  }
}
