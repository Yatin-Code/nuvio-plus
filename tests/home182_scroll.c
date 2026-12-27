// Offline Linux unit test. Unused SDL/GL functions drop out at link time.
#include "../src/home.c"
#include <assert.h>

static void moveTest(float dt, float target, int frames) {
  float pos = 0, vel = 0, rem = 0;
  int failed = 0;
  for (int i = 0; i < frames; ++i) {
    float last = pos;
    pos = homeTvScrollStep(&vel, &rem, last, target, dt, 0);
    failed |= pos != roundf(pos) || pos < last || pos > target;
  }
  printf("target %.0f, after %d frames %.3f, velocity %.3f\n", target, frames, pos, vel);
  fflush(stdout);
  assert(!failed && pos == target && vel == 0 && rem == 0);
}

int main(void) {
  moveTest(.0167f, 443, 16);
  moveTest(.034f, 443, 12);
  moveTest(.0083f, 390, 40);
  moveTest(.016f, 0, 2);
  float x=0, v=0, rem=0;
  for (int i=0; i<4; i++) x=homeTvScrollStep(&v,&rem,x,224,.016f,0);
  assert(x>0 && x<224);
  for (int i=0; i<20; i++) x=homeTvScrollStep(&v,&rem,x,480,.016f,0);
  assert(x==480 && v==0);
  x=homeTvScrollStep(&v,&rem,x,100,.016f,0);
  assert(x>100 && x<480);
  assert(homeTvScrollStep(&v,&rem,x,x,.016f,0)==x && v==0);
  assert(homeTvScrollStep(&v,&rem,x,1,.016f,1)==1 && v==0);
  assert(homeModernRowTarget(5*414,5,6)==2062);
  assert(homeModernRowTarget(0,0,1)==0);
  assert(homeModernRowTarget(414,1,6)==414);
  puts("PASS T263/T298");
}
