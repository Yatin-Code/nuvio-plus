#include "fontefiltro.h"
#include <assert.h>
int main(void) {
  int c = FONTEFILTRO_LINGUAS;
  uint64_t it = fontefiltro_bit(c,2), fr = fontefiltro_bit(c,4);
  assert(fontefiltro_valores(c,"Movie.FRENCH.iT.1080p") == fr);
  assert(fontefiltro_valores(c,"iT") == 0);
  assert(fontefiltro_valores(c,"Movie.iT.IT") == it);
  assert(fontefiltro_valores(c,"Movie.it.1080p") == it);
  assert(fontefiltro_valores(c,"Movie.iT.ITALIAN.FRENCH") == (it|fr));
}
