// Navigation and selection state for the poster list chooser (T184).
// UI owns the lifetime; no account, network, rendering or persistence here.
#ifndef NV_LISTPICKER_H
#define NV_LISTPICKER_H
// 64 personal lists plus five local states and a watchlist must all fit.
#define LP_MAX 72
#define LP_SOURCES_MAX 4

typedef struct {
  int source;                 // 0 local; positive values are connected services
  int group;                  // 0 independent; same nonzero group is exclusive
  int initial, selected;      // snapshot at open and current tentative choice
  long id;                    // stable provider-specific list ID
  char label[128];
} LPEntry;

enum { LP_SOURCE, LP_LIST, LP_SAVE };
enum { LP_UP, LP_DOWN, LP_LEFT, LP_RIGHT, LP_ENTER };
enum { LP_NO_ACTION, LP_TOGGLED, LP_SUBMIT };

typedef struct {
  LPEntry entries[LP_MAX];
  int n, sources[LP_SOURCES_MAX], nsources;
  int active, column, focus, last, return_list, rtl;
  int first_visible, visible_rows;
} ListPicker;

// Returns 1 on success; refuses invalid inputs and oversized lists without
// changing the destination. Inputs are copied; callers retain ownership.
int lp_init(ListPicker *p, const LPEntry *entries, int n, int rtl, int visible_rows);
// Applies one remote-control key and returns action for the caller.
int lp_key(ListPicker *p, int key);
// Returns number of selected labels, writing a comma-separated summary safely.
int lp_summary(const ListPicker *p, int source, char *out, unsigned cap);
#endif
