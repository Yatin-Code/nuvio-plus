// Focused offline MDBList scrobble min_progress reference cases.
#include <assert.h>
#include <math.h>
#include <stdio.h>
int mdbtrack_completion_threshold(double selected, double content_end);
int main(void) {
  assert(mdbtrack_completion_threshold(80, NAN) == 80);
  assert(mdbtrack_completion_threshold(90, 85.7) == 85);
  assert(mdbtrack_completion_threshold(95, 60) == 95);
  assert(mdbtrack_completion_threshold(80, 99.9) == 99);
  assert(mdbtrack_completion_threshold(100, 100) == 100);
  assert(mdbtrack_completion_threshold(NAN, NAN) == 80);
  assert(mdbtrack_completion_threshold(90, 101) == 100);
  puts("PASS MDBList scrobble threshold selection");
  return 0;
}
