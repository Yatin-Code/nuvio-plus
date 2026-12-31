// Offline parser regression: malformed numeric IDs must terminate and fail.
#include "../src/mdblistciclo.c"
#include <assert.h>
int main(void) {
  MdbIds ids;
  assert(!idsDeLinha("t,", &ids));
  assert(!idsDeLinha("v", &ids));
  assert(idsDeLinha("t12345", &ids));
  assert(ids.tmdb == 12345);
  return 0;
}
