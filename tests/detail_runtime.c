#include "detail_runtime.h"
#include <assert.h>
int main(void) {
  const char *cases[][2] = {
    {"Season 3",""}, {"TV-14",""}, {"1 óra 30 perc",""}, {"2 episodes",""},
    {"Unknown (2019)",""}, {"Unknown","Unknown"}, {"0 min",""}, {"",""},
    {"2 hours 15 minutes","2h 15m"}, {"1 hr","1h"}, {"125","2h 5m"}, {"90 min","1h 30m"}, {"120","2h"}, {"45","45m"},
    {"01:30","1h 30m"}, {"45 perc","45m"}, {"45'","45m"}, {"1.5h","1h 30m"},
    {"2h 15m","2h 15m"}, {"142 min","2h 22m"}, {"999999999999999999999",""}
  };
  char s[64];
  for (size_t i=0; i<sizeof cases / sizeof *cases; ++i) {
    detailRuntime(cases[i][0],s,sizeof s);
    assert(!strcmp(s,cases[i][1]));
  }
  puts("detail runtime PASS");
}
