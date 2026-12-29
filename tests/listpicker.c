#include "listpicker.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const LPEntry e[] = {
  {0, 1, 0, 0, 1, "Watching"}, {0, 1, 0, 0, 2, "Completed"},
  {1, 0, 0, 0, 3, "Watchlist"}, {1, 0, 1, 1, 4, "Horror"}, {1, 0, 0, 0, 5, "Comedy"}
};
static ListPicker open_picker(int rtl, int rows) { ListPicker p; assert(lp_init(&p,e,5,rtl,rows)); return p; }
static void press(ListPicker *p, int k, int col, int focus) { lp_key(p,k); assert(p->column==col); if (col!=LP_SAVE) assert(p->focus==focus); }
int main(void) {
  ListPicker p = open_picker(0,2); char b[128];
  assert(p.column==LP_SOURCE && p.focus==1);
  press(&p,LP_UP,LP_SOURCE,0); press(&p,LP_UP,LP_SOURCE,0); press(&p,LP_DOWN,LP_SOURCE,1); press(&p,LP_DOWN,LP_SAVE,0); press(&p,LP_UP,LP_SOURCE,1);
  press(&p,LP_LEFT,LP_SOURCE,1); press(&p,LP_RIGHT,LP_LIST,2); press(&p,LP_DOWN,LP_LIST,3); press(&p,LP_DOWN,LP_LIST,4);
  assert(p.first_visible==1); press(&p,LP_LEFT,LP_SOURCE,1); press(&p,LP_RIGHT,LP_LIST,4); press(&p,LP_DOWN,LP_SAVE,0); press(&p,LP_UP,LP_LIST,4);
  assert(lp_key(&p,LP_ENTER)==LP_TOGGLED); assert(lp_summary(&p,1,b,sizeof b)==2 && !strcmp(b,"Horror, Comedy"));
  { char tiny[4]; assert(lp_summary(&p,1,tiny,sizeof tiny)==2 && tiny[3]==0); }
  press(&p,LP_LEFT,LP_SOURCE,1); press(&p,LP_UP,LP_SOURCE,0); press(&p,LP_ENTER,LP_LIST,0); assert(lp_key(&p,LP_ENTER)==LP_TOGGLED); press(&p,LP_DOWN,LP_LIST,1); assert(lp_key(&p,LP_ENTER)==LP_TOGGLED); assert(!p.entries[0].selected && p.entries[1].selected);
  p=open_picker(1,2); press(&p,LP_RIGHT,LP_SOURCE,1); press(&p,LP_LEFT,LP_LIST,2); press(&p,LP_RIGHT,LP_SOURCE,1);
  assert(lp_init(&p,e,2,0,2)); assert(p.column==LP_LIST && p.focus==0); press(&p,LP_RIGHT,LP_SAVE,0); press(&p,LP_UP,LP_LIST,1); press(&p,LP_DOWN,LP_SAVE,0); assert(lp_key(&p,LP_ENTER)==LP_SUBMIT);
  { ListPicker previous=p; assert(!lp_init(&p,e,LP_MAX+1,0,2)); assert(!memcmp(&p,&previous,sizeof p)); assert(!lp_init(&p,e,2,0,0)); }
  { LPEntry many[LP_MAX] = {{0}};
    for (int i = 0; i < LP_MAX; i++) { many[i].source = i < 5 ? 0 : 1; many[i].id = i; snprintf(many[i].label, sizeof many[i].label, "List %d", i); }
    assert(lp_init(&p, many, LP_MAX, 0, 6)); assert(p.n == LP_MAX && p.nsources == 2);
  }
  puts("listpicker: PASS"); return 0;
}
