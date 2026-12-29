#include "listpicker.h"
#include <stdio.h>
#include <string.h>

static int source_slot(const ListPicker *p, int source) {
  for (int i = 0; i < p->nsources; i++) if (p->sources[i] == source) return i;
  return -1;
}
static int visible(const ListPicker *p, int i) {
  return i >= 0 && i < p->n && (p->nsources == 1 || p->entries[i].source == p->sources[p->active]);
}
static int step_list(const ListPicker *p, int i, int step) {
  for (i += step; i >= 0 && i < p->n; i += step) if (visible(p, i)) return i;
  return -1;
}
static int first(const ListPicker *p) { return step_list(p, -1, 1); }
static int last(const ListPicker *p) { return step_list(p, p->n, -1); }
static int row(const ListPicker *p, int i) {
  int n = 0;
  for (int j = 0; j < i; j++) if (visible(p, j)) n++;
  return n;
}
static void focus_list(ListPicker *p, int i) {
  int r;
  if (!visible(p, i)) return;
  p->column = LP_LIST; p->focus = p->last = i; p->return_list = 1;
  r = row(p, i);
  if (r < p->first_visible) p->first_visible = r;
  if (r >= p->first_visible + p->visible_rows) p->first_visible = r - p->visible_rows + 1;
}
static void focus_source(ListPicker *p, int source) {
  if (source < 0 || source >= p->nsources) return;
  p->column = LP_SOURCE; p->return_list = 0;
  if (source != p->active) { p->active = source; p->last = -1; p->first_visible = 0; }
  p->focus = source;
}
int lp_init(ListPicker *p, const LPEntry *entries, int n, int rtl, int visible_rows) {
  ListPicker v;
  if (!p || !entries || n < 1 || n > LP_MAX || visible_rows < 1) return 0;
  memset(&v, 0, sizeof v); v.n = n; v.last = -1; v.rtl = !!rtl; v.visible_rows = visible_rows;
  for (int i = 0; i < n; i++) {
    if (entries[i].source < 0 || !memchr(entries[i].label, 0, sizeof entries[i].label)) return 0;
    v.entries[i] = entries[i];
    if (source_slot(&v, entries[i].source) < 0) {
      if (v.nsources == LP_SOURCES_MAX) return 0;
      v.sources[v.nsources++] = entries[i].source;
    }
  }
  for (int i = 0; i < v.nsources; i++) if (v.sources[i] != 0) { v.active = i; break; }
  if (v.nsources > 1) { v.column = LP_SOURCE; v.focus = v.active; }
  else focus_list(&v, first(&v));
  *p = v; return 1;
}
int lp_key(ListPicker *p, int key) {
  int end, next;
  if (!p || p->n < 1 || p->n > LP_MAX || p->nsources < 1 || p->active < 0 || p->active >= p->nsources) return LP_NO_ACTION;
  end = (key == (p->rtl ? LP_LEFT : LP_RIGHT));
  if (key == LP_ENTER) {
    if (p->column == LP_SOURCE) focus_list(p, visible(p, p->last) ? p->last : first(p));
    else if (p->column == LP_SAVE) return LP_SUBMIT;
    else if (p->column == LP_LIST && visible(p, p->focus)) {
      int i = p->focus;
      p->entries[i].selected = !p->entries[i].selected;
      // Status destinations in the same selection group are exclusive.
      if (p->entries[i].group && p->entries[i].selected)
        for (int j = 0; j < p->n; j++)
          if (j != i && p->entries[j].group == p->entries[i].group) p->entries[j].selected = 0;
      return LP_TOGGLED;
    }
    return LP_NO_ACTION;
  }
  if (p->column == LP_SOURCE) {
    if (key == LP_UP && p->active > 0) focus_source(p, p->active - 1);
    else if (key == LP_DOWN) { if (p->active + 1 < p->nsources) focus_source(p, p->active + 1); else p->column = LP_SAVE; }
    else if (end) focus_list(p, visible(p, p->last) ? p->last : first(p));
  } else if (p->column == LP_SAVE) {
    if (key == LP_UP) {
      if (p->nsources == 1) focus_list(p, last(p));
      else if (p->return_list) focus_list(p, visible(p, p->last) ? p->last : first(p));
      else focus_source(p, p->active);
    }
  } else if (p->column == LP_LIST) {
    if (key == LP_UP && (next = step_list(p, p->focus, -1)) >= 0) focus_list(p, next);
    else if (key == LP_DOWN) { next = step_list(p, p->focus, 1); if (next >= 0) focus_list(p, next); else p->column = LP_SAVE; }
    else if (end) p->column = LP_SAVE;
    else if ((key == LP_LEFT || key == LP_RIGHT) && p->nsources > 1) focus_source(p, p->active);
  }
  return LP_NO_ACTION;
}
int lp_summary(const ListPicker *p, int source, char *out, unsigned cap) {
  unsigned used = 0; int count = 0, full = 0;
  if (!p || !out || !cap || p->n < 0 || p->n > LP_MAX) return 0;
  out[0] = 0;
  for (int i = 0; i < p->n; i++) if (p->entries[i].source == source && p->entries[i].selected) {
    int written = full ? 0 : snprintf(out + used, cap - used, "%s%s", count ? ", " : "", p->entries[i].label);
    count++;
    if (!full && (written < 0 || (unsigned)written >= cap - used)) full = 1;
    if (!full) used += (unsigned)written;
  }
  return count;
}
