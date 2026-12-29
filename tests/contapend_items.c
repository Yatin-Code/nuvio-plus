// Individual account-library mutations, exercised against a fake server.
#define main contapend_fixture_main
#define sessao_rpc fixture_rpc
#include "contapend.c"
#undef main
#undef sessao_rpc

static int fullPush, itemPush, itemDelete, failPush, failDelete, concurrentAdd, maxPushBatch, maxDelBatch;
static char lastDelType[16];
static int addDuplicates;
char *sessao_rpc(const char *fn, const char *body, int *st) {
  if (!strcmp(fn, "sync_pull_library")) {
    char *r = fixture_rpc(fn, body, st);
    if (concurrentAdd) { concurrentAdd = 0; addLib(1, "tt0000099", 1700000000000LL); }
    if (addDuplicates) {
      free(r);
      *st = 200;
      return strdup("[{\"content_id\":\"tt0000050\",\"content_type\":\"series\",\"added_at\":100},"
                    "{\"content_id\":\"tt0000050\",\"content_type\":\"series\",\"added_at\":9999999999999}]");
    }
    return r;
  }
  if (!strcmp(fn, "sync_push_library")) { fullPush++; *st = 500; return strdup("{}"); }
  if (!strcmp(fn, "sync_push_library_items") || !strcmp(fn, "sync_delete_library_items")) {
    int del = !strcmp(fn, "sync_delete_library_items");
    int profile = (int)js_num(body, NULL, "p_profile_id", 0), batchCount = 0;
    const char *a = js_array(body, NULL, del ? "p_keys" : "p_items"), *q;
    assert(profile == 1 && a && strstr(body, "\"p_origin_client_id\":\"cliente-teste\""));
    if (del ? failDelete : failPush) { *st = 503; return strdup("{}"); }
    if (del) itemDelete++; else itemPush++;
    for (q = a; q; q = js_prox(js_fim(q))) {
      char id[24], type[16]; int k = -1;
      batchCount++;
      assert(js_texto(q, js_fim(q), "content_id", id, sizeof id));
      assert(js_texto(q, js_fim(q), "content_type", type, sizeof type));
      if (del) snprintf(lastDelType, sizeof lastDelType, "%s", type);
      for (int i = 0; i < nLib; i++) if (lib[i].perfil == profile && !strcmp(lib[i].id, id)) { k = i; break; }
      if (del) { if (k >= 0) lib[k] = lib[--nLib]; }
      else if (k < 0) addLib(profile, id, (long long)js_num(q, js_fim(q), "added_at", 0));
    }
    if (del && batchCount > maxDelBatch) maxDelBatch = batchCount;
    if (!del && batchCount > maxPushBatch) maxPushBatch = batchCount;
    *st = 200; return strdup("null");
  }
  return fixture_rpc(fn, body, st);
}
static void reset(void) {
  zerar();
  fullPush = itemPush = itemDelete = failPush = failDelete = concurrentAdd = maxPushBatch = maxDelBatch = addDuplicates = 0;
  lastDelType[0] = 0;
}
int main(void) {
  contapend_relogio(relogio); contapend_sem_fio(1);
  // 1. Last-item delete uses sync_delete_library_items and never sync_push_library.
  reset(); addLib(1, "tt0000001", 1700000000000LL);
  assert(contapend_lista("tt0000001", "movie", "Film", "", 0) == 1);
  assert(contapend_enviar() == 1 && !temLib(1, "tt0000001"));
  assert(itemDelete == 1 && fullPush == 0 && contapend_pendentes() == 0 && !strcmp(lastDelType, "movie"));

  // 2. Concurrent remote add right after pull is preserved when pushing a new item.
  reset(); addLib(1, "tt0000001", 1700000000000LL);
  assert(contapend_lista("tt0000002", "movie", "Film", "", 1) == 1);
  concurrentAdd = 1;
  assert(contapend_enviar() == 1 && temLib(1, "tt0000001") && temLib(1, "tt0000002") && temLib(1, "tt0000099"));
  assert(itemPush == 1 && fullPush == 0);

  // 3. Push failure leaves item pending; retry succeeds without full push.
  reset(); assert(contapend_lista("tt0000002", "movie", "Film", "", 1) == 1);
  failPush = 1;
  assert(contapend_enviar() == -1 && contapend_pendentes() == 1 && fullPush == 0);
  failPush = 0;
  assert(contapend_enviar() == 1 && contapend_pendentes() == 0 && temLib(1, "tt0000002"));

  // 4. Partial failure (push ok, delete 503): retry does not re-push pushed item.
  reset(); addLib(1, "tt0000001", 1700000000000LL);
  assert(contapend_lista("tt0000002", "movie", "Film", "", 1) == 1);
  assert(contapend_lista("tt0000001", "movie", "Film", "", 0) == 1);
  failDelete = 1;
  assert(contapend_enviar() == -1 && itemPush == 1 && itemDelete == 0 && temLib(1, "tt0000002") && temLib(1, "tt0000001"));
  assert(contapend_pendentes() == 2 && fullPush == 0);
  failDelete = 0;
  assert(contapend_enviar() == 2 && itemPush == 1 && itemDelete == 1 && !temLib(1, "tt0000001") && temLib(1, "tt0000002"));
  assert(contapend_pendentes() == 0 && fullPush == 0);

  // 5. Duplicate remote rows: newer remote re-add supersedes older local delete.
  reset(); addDuplicates = 1; agora = 1700000000000LL;
  assert(contapend_lista("tt0000050", "series", "Show", "", 0) == 1);
  assert(contapend_enviar() == 1 && itemDelete == 0 && fullPush == 0 && contapend_pendentes() == 0);

  // 6. Batching: >500 items split into <=500 batches.
  reset();
  for (int i = 1; i <= 502; i++) {
    char id[24];
    snprintf(id, sizeof id, "tt%07d", i);
    assert(contapend_lista(id, "movie", "Bulk", "", 1) == 1);
  }
  assert(contapend_enviar() == 502 && itemPush == 2 && maxPushBatch == 500 && fullPush == 0 && contapend_pendentes() == 0);
  for (int i = 1; i <= 502; i++) {
    char id[24];
    snprintf(id, sizeof id, "tt%07d", i);
    assert(contapend_lista(id, "movie", "Bulk", "", 0) == 1);
  }
  assert(contapend_enviar() == 502 && itemDelete == 2 && maxDelBatch == 500 && fullPush == 0 && libDe(1) == 0 && contapend_pendentes() == 0);

  puts("contapend_items: PASS"); return 0;
}
