// Focused canonical personal-ratings account boundary; fake services and no network.
#define main tracking_fixture_unused_main
#include "tracking_rating_source.c"
#undef main
#ifdef TEST_REAL_DISK
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef TEST_EXPORT_SYNC
// Isolate public account export from unrelated device, session and UI stores.
static int testDevicePresent;
#ifdef TEST_REAL_DISK
const char *__wrap_dados_aparelho_id(void) { return testDevicePresent ? "fixture-tv" : ""; }
#else
const char *dados_aparelho_id(void) { return testDevicePresent ? "fixture-tv" : ""; }
#endif
const char *sessao_usuario(void) { return ""; }
int experiencia_modo(void) { return 0; }
int experiencia_addon_desprezado(void) { return 0; }
int experiencia_layout_oficial(void) { return 0; }
int experiencia_layout_gravado(void) { return 0; }
int perfis_ativo_addons(void) { return 0; }
#ifndef TEST_REAL_RULE
int fonteregra_mesclar(const char *base, char **saida) { (void)base; *saida = NULL; return 0; }
#endif
VideoLegendaEstilo *player_leg_estilo(void) { static VideoLegendaEstilo estilo; return &estilo; }
void player_leg_estilo_carregar(void) {}
#endif
#if defined(TEST_FULL_SYNC) && defined(TEST_REAL_DISK)
#include "ratings_sync_services.inc"
static const char *testReadFailure, *testWriteFailure;
static int testRenameFailure;
static const char *testDeleteFailure;
int __real_dados_apagar(const char *);
int __wrap_dados_apagar(const char *name) {
  if (testDeleteFailure && !strcmp(name, testDeleteFailure)) return 0;
  return __real_dados_apagar(name);
}
int __real_dados_gravar(const char *, const char *);
int __wrap_dados_gravar(const char *name, const char *text) {
  if (testWriteFailure && !strcmp(name, testWriteFailure)) return 0;
  return __real_dados_gravar(name, text);
}
int __real_rename(const char *, const char *);
int __wrap_rename(const char *old, const char *newname) {
  if (testRenameFailure && strstr(newname, "/player.txt")) return -1;
  return __real_rename(old, newname);
}

char *__real_dados_ler(const char *name);
int __real_dados_ler_verificado(const char *name, char **out);
char *__wrap_dados_ler(const char *name) {
  if (testReadFailure && !strcmp(name, testReadFailure)) return NULL;
  return __real_dados_ler(name);
}
int __wrap_dados_ler_verificado(const char *name, char **out) {
  if (testReadFailure && !strcmp(name, testReadFailure)) { *out = NULL; return -1; }
  return __real_dados_ler_verificado(name, out);
}
#endif
static int failNextAllocation;
static int failAtAllocation, allocationCount, allocationFailed;
static size_t failMallocSize;
void *__real_malloc(size_t);
void *__real_realloc(void *, size_t);
char *__real_strndup(const char *, size_t);
char *__real_strdup(const char *);
static int shouldFail(void) {
  if (failNextAllocation) { failNextAllocation = 0; return 1; }
  if (failAtAllocation && ++allocationCount == failAtAllocation) { allocationFailed = 1; return 1; }
  return 0;
}
void *__wrap_malloc(size_t n) {
  if (failMallocSize && n == failMallocSize) { failMallocSize = 0; allocationFailed = 1; return NULL; }
  return shouldFail() ? NULL : __real_malloc(n);
}
void *__wrap_realloc(void *p, size_t n) { return shouldFail() ? NULL : __real_realloc(p, n); }
char *__wrap_strndup(const char *p, size_t n) { return shouldFail() ? NULL : __real_strndup(p, n); }
char *__wrap_strdup(const char *p) { return shouldFail() ? NULL : __real_strdup(p); }
int main(void) {
  int v = 7; char *out = NULL;
#ifdef TEST_REAL_DISK
  const char *dir = getenv("NUVIO_DADOS");
  assert(dir && !strncmp(dir, "/tmp/nuvio-ratings-sync.", 24));
  dados_iniciar(NULL);
  assert(!strcmp(dados_dir(), dir));
  assert(dados_gravar("fonteregra.txt", "shared fixture\n"));
  assert(dados_gravar("player.txt", "device fixture\n"));
#endif
#if defined(TEST_FULL_SYNC) && defined(TEST_REAL_DISK)
  /* A failed outer object copy must not be reported as a completed restore. */
  failNextAllocation = 1;
  assert(ajustes_aplicar_blob("{}") == -1);
  assert(ajustes_aplicar_blob("{\"bad\":1,}") == -1);
#endif
  assert(ratingsContaLer("{}", &v) == 0 && v == 7);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"", &v) == -1 && v == 7);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\" {\"x\":1}}}}", &v) == -1 && v == 7);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\" \"other\":1}}}", &v) == -1 && v == 7);
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\",}}}", 0, &out) == -1 && !out);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{}}}", &v) == 0 && v == 7);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"show_meta_comments\":true}}}", &v) && v == 0);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"  MDBList  \"}}}}", &v) && v == 3);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"Simkl\"}}}", &v) && v == 2);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"trakt\",\"rating_source\":\"mdblist\"}}}", &v) && v == 3);
  assert(ratingsContaLer("{\"fea\\u0074ures\":{\"trakt_sett\\u0069ngs\":{\"rating_sour\\u0063e\":\"simkl\"}}}", &v) && v == 2);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"md\\blist\"}}}", &v) && v == 0);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\\u0000junk\"}}}", &v) && v == 0);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"\\u00a0MDBList\\ufeff\"}}}", &v) && v == 3);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"other\":{\"rating_source\":\"trakt\"}}}}", &v) && v == 0);
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"unknown\"}}}", &v) && v == 0);
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"other\":42}}}", 3, &out));
  assert(out && strstr(out, "\"rating_source\"") && strstr(out, "\"mdblist\"") && strstr(out, "\"other\":42")); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", 0, &out));
  assert(out && ratingsContaLer(out, &v) && v == 0); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"trakt\",\"extra\":12},\"unrelated\":[1,{\"x\":2}]}},\"other\":true}", 0, &out) == 1);
  assert(out && ratingsContaLer(out, &v) && v == 0 && strstr(out, "\"extra\":12") && strstr(out, "\"unrelated\":[1,{\"x\":2}]") && strstr(out, "\"other\":true")); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"\"}}}}", 0, &out) == 0 && !out);
  assert(ratingsContaMesclar("{\"fea\\u0074ures\":{\"trakt_sett\\u0069ngs\":{\"rating_sour\\u0063e\":\"mdblist\",\"other\":42}}}", 0, &out) == 1);
  assert(out && ratingsContaLer(out, &v) && v == 0 && strstr(out, "\"other\":42")); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"unrelated\\u0000junk\":42}", 0, &out) == -1 && !out);
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{\"other\\\\u0000junk\":42}}}", 0, &out) == 1);
  assert(out && strstr(out, "other\\\\u0000junk")); free(out); out = NULL;
  v = 7;
  assert(ratingsContaLer("{\"features\\u0000junk\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", &v) == -1 && v == 7);
  assert(ratingsContaMesclar("{\"features\":{\"old\":1},\"features\":{\"trakt_settings\":{\"rating_source\":\"trakt\",\"rating_source\":\"mdblist\"},\"last\":2}}", 0, &out) == 1);
  assert(out && ratingsContaLer(out, &v) && v == 0);
  { const char *features, *end, *last, *lastend;
    assert(ajJsonGetChecked(out, out + strlen(out), "features", &features, &end) == 1);
    assert(ajJsonGetChecked(features, end, "last", &last, &lastend) == 1 && *last == '2');
    assert(ajJsonGetChecked(features, end, "old", &last, &lastend) == 0);
  }
  free(out); out = NULL;
  assert(ratingsContaMesclar("{\"\":42,\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", 0, &out) == 1);
  assert(out && strstr(out, "\"\":42") && ratingsContaLer(out, &v) && v == 0); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"a\\nb\\tc\\rd\\be\\ff\":7}", 0, &out) == 1);
  { const char *value, *end;
    assert(out && ajJsonGetChecked(out, out + strlen(out), "a\nb\tc\rd\be\ff", &value, &end) == 1 && *value == '7');
  }
  free(out); out = NULL;
  assert(ratingsContaMesclar("{}", 0, &out));
  assert(out && ratingsContaLer(out, &v) && v == 0); free(out); out = NULL;
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":false}}", 3, &out) == -1 && !out);
  v = 7; failNextAllocation = 1;
  assert(ratingsContaLer("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", &v) == -1 && v == 7 && !failNextAllocation);
  for (int i = 1; i < 200; ++i) {
    v = 7; allocationCount = allocationFailed = 0; failAtAllocation = i;
    int result = ratingsContaLer("{\"fea\\u0074ures\":{\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"mdblist\"}}}}", &v);
    failAtAllocation = 0;
    if (allocationFailed) assert(result == -1 && v == 7);
    else { assert(result == 1 && v == 3); break; }
    assert(i < 199);
  }
  failNextAllocation = 1;
  assert(ratingsContaMesclar("{\"features\":{\"trakt_settings\":{}}}", 3, &out) == -1 && !out && !failNextAllocation);
  for (int i = 1; i < 200; ++i) {
    allocationCount = allocationFailed = 0; failAtAllocation = i;
    char *web = ajustesWebBlob("{\"features\":{\"other\":42},\"other_root\":12}");
    failAtAllocation = 0;
    if (allocationFailed) assert(!web);
    else { assert(web && strstr(web, "other_root")); free(web); break; }
    assert(i < 199);
  }
  for (int i = 1; i < 500; ++i) {
    const char *base = "{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\",\"other\":42}}}";
    allocationCount = allocationFailed = 0; failAtAllocation = i;
    int result = ratingsContaMesclar(base, 0, &out);
    failAtAllocation = 0;
    if (allocationFailed) {
      assert(result == -1 && !out);
    } else {
      assert(result == 1 && out && strstr(out, "\"other\":42"));
      assert(ratingsContaLer(out, &v) && v == 0); free(out); out = NULL;
      break;
    }
    assert(i < 499);
  }
#ifdef TEST_EXPORT_SYNC
  valor[AJ_RATINGS_FONTE] = 0;
  assert(ajustes_mesclar_blob("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", &out) > 0);
  assert(out && ratingsContaLer(out, &v) && v == 0); free(out); out = NULL;
  for (int i = 1; i < 4000; ++i) {
    const char *base = "{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}";
    allocationCount = allocationFailed = 0; failAtAllocation = i;
    int result = ajustes_mesclar_blob(base, &out);
    failAtAllocation = 0;
    if (allocationFailed) {
      if (result != 0 || out) fprintf(stderr, "public export ignored allocation failure at %d (result=%d output=%d)\n", i, result, out != NULL);
      assert(result == 0 && !out);
    }
    else { assert(result > 0 && out && ratingsContaLer(out, &v) && v == 0); free(out); out = NULL; break; }
    assert(i < 3999);
  }
#ifdef TEST_DEVICE_EXPORT
  testDevicePresent = 1;
#ifdef TEST_REAL_DISK
  char dirPath[1024];
  assert(snprintf(dirPath, sizeof dirPath, "%s/player-externo.txt", dados_dir()) > 0);
  assert(mkdir(dirPath, 0700) == 0);
  assert(ajustes_mesclar_blob("{}", &out) == 0 && !out);
  assert(rmdir(dirPath) == 0);
#else
  fixtureReadError = 1;
  assert(ajustes_mesclar_blob("{}", &out) == 0 && !out && !fixtureReadError);
  fixtureReadError = 4; // three shared stores succeed; first device read fails
  assert(ajustes_mesclar_blob("{}", &out) == 0 && !out && !fixtureReadError);
#endif
  for (int i = 1; i < 4000; ++i) {
    const char *base = "{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}";
    allocationCount = allocationFailed = 0; failAtAllocation = i;
    int result = ajustes_mesclar_blob(base, &out);
    failAtAllocation = 0;
    if (allocationFailed) {
      if (result != 0 || out) fprintf(stderr, "device export ignored allocation failure at %d (result=%d output=%d)\n", i, result, out != NULL);
      assert(result == 0 && !out);
    } else {
      assert(result > 0 && out && strstr(out, "\"c_devices_v1\"") && strstr(out, "\"fixture-tv\"") && ratingsContaLer(out, &v) && v == 0);
#ifdef TEST_REAL_DISK
      assert(strstr(out, "73686172656420666978747572650a") && strstr(out, "64657669636520666978747572650a"));
#endif
      free(out); out = NULL; break;
    }
    assert(i < 3999);
  }
  testDevicePresent = 0;
#endif
#ifdef TEST_REAL_RULE
  for (int i = 1; i < 4000; ++i) {
    const char *base = "{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}},\"stream_auto_play_regex\":\"old\",\"stream_auto_play_selected_addons\":[\"old\"],\"stream_auto_play_selected_plugins\":[\"old\"]}";
    allocationCount = allocationFailed = 0; failAtAllocation = i;
    int result = ajustes_mesclar_blob(base, &out);
    failAtAllocation = 0;
    if (allocationFailed) {
      if (result != 0 || out) fprintf(stderr, "rule export ignored allocation failure at %d (result=%d output=%d)\n", i, result, out != NULL);
      assert(result == 0 && !out);
    } else {
      assert(result > 0 && out && ratingsContaLer(out, &v) && v == 0);
      assert(strstr(out, "\"stream_auto_play_regex\":\"\"") &&
             strstr(out, "\"stream_auto_play_selected_addons\":[]") &&
             strstr(out, "\"stream_auto_play_selected_plugins\":[]"));
      free(out); out = NULL; break;
    }
    assert(i < 3999);
  }
#endif
#endif
#ifdef TEST_FULL_SYNC
  valor[AJ_RATINGS_FONTE] = 0;
  assert(ajustes_mesclar_blob("{\"features\":{\"trakt_settings\":{\"rating_source\":\"mdblist\"}}}", &out) > 0);
  assert(out && ratingsContaLer(out, &v) && v == 0);
  /* S016 export: the device splash state rides layout_settings as the
   * reference boolean; disabling locally rewrites it, and a matching blob
   * is not rewritten again. */
  assert(strstr(out, "\"startup_splash_enabled\":{\"type\":\"boolean\",\"value\":true}"));
  valor[AJ_ABERTURA] = 3;
  { char *flipped; assert(ajustes_mesclar_blob(out, &flipped) > 0 && flipped);
    assert(strstr(flipped, "\"startup_splash_enabled\":{\"type\":\"boolean\",\"value\":false}"));
    { char *same; assert(ajustes_mesclar_blob(flipped, &same) == 0 && !same); }
    free(flipped); }
  valor[AJ_RATINGS_FONTE] = 3;
  ajustes_aplicar_blob(out);
  assert(valor[AJ_RATINGS_FONTE] == 0); free(out); out = NULL;
#ifdef TEST_REAL_DISK
  testDevicePresent = 0; testWriteFailure = "fonteregra.txt";
  assert(ajustes_aplicar_blob("{\"c_settings_v1\":{\"values\":{},\"store0\":\"6e65772064617461\"}}") == -1);
  testWriteFailure = NULL;
  { char *old = dados_ler("fonteregra.txt"); assert(old && !strcmp(old, "shared fixture\n")); free(old); }
  testDevicePresent = 1; testRenameFailure = 1;
  assert(ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":\"6e65772064617461\"}}}}") == -1);
  testRenameFailure = 0;
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "device fixture\n")); free(old); }
  testDevicePresent = 1; testReadFailure = "player.txt";
  assert(ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":\"6e65772064617461\"}}}}") == -1);
  testReadFailure = NULL;
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "device fixture\n")); free(old); }
  testDevicePresent = 0; testReadFailure = "fonteregra.txt";
  assert(ajustes_aplicar_blob("{\"c_settings_v1\":{\"values\":{},\"store0\":\"6e65772064617461\"}}") == -1);
  testReadFailure = NULL;
  { char *old = dados_ler("fonteregra.txt"); assert(old && !strcmp(old, "shared fixture\n")); free(old); }
  assert(dados_gravar("fileirasui-p2.txt", "linha shared1\nlimite 3\n"));
  testDevicePresent = 1; testReadFailure = "fileirasui-p2.txt";
  assert(ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file8\":\"6c696d69746520350a\"}}}}") == -1);
  testReadFailure = NULL;
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, "linha shared1\nlimite 3\n")); free(old); }
  testDevicePresent = 0; testReadFailure = "fileirasui-p2.txt";
  assert(ajustes_aplicar_blob("{\"c_settings_v1\":{\"values\":{},\"store1\":\"6c696e686120696e636f6d696e670a\"}}") == -1);
  testReadFailure = NULL;
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, "linha shared1\nlimite 3\n")); free(old); }
  testDevicePresent = 1; testReadFailure = "player.txt";
  assert(ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":null}}}}") == -1);
  testReadFailure = NULL;
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "device fixture\n")); free(old); }
  ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":\"6e65772064617461\"}}}}");
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "new data")); free(old); }
  testDevicePresent = 0;
  ajustes_aplicar_blob("{\"c_settings_v1\":{\"values\":{},\"store0\":\"6e65772064617461\"}}");
  { char *old = dados_ler("fonteregra.txt"); assert(old && !strcmp(old, "new data")); free(old); }
  testDevicePresent = 1;
  ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file8\":\"6c696d69746520350a\"}}}}");
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, "linha shared1\nlimite 5\n")); free(old); }
  testDevicePresent = 0;
  ajustes_aplicar_blob("{\"c_settings_v1\":{\"values\":{},\"store1\":\"6c696e686120696e636f6d696e670a\"}}");
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, "linha incoming\nlimite 5\n")); free(old); }
  testDevicePresent = 1; testDeleteFailure = "player.txt";
  assert(ajustes_aplicar_blob("{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":null}}}}") == -1);
  testDeleteFailure = NULL;
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "new data")); free(old); }
  /* Missing settings are different from a failed scoped JSON lookup. */
  testDevicePresent = 1; failNextAllocation = 1;
  assert(ajustesDeviceAplicar("{\"c_devices_v1\":{\"fixture-tv\":{\"values\":{},\"files\":{}}}}") == -1);
  testReadFailure = "envio-151.txt";
  assert(ajustesDeviceAplicar("{\"c_devices_v1\":{\"fixture-tv\":{\"values\":{},\"files\":{}}}}") == -1);
  testReadFailure = NULL;
  testWriteFailure = "envio-151.txt";
  assert(dados_apagar("envio-151.txt") || 1);
  assert(ajustesDeviceAplicar("{\"c_devices_v1\":{\"fixture-tv\":{\"values\":{},\"files\":{}}}}") == -1);
  testWriteFailure = NULL;
  /* OOM in theme_settings or trakt_settings lookup must fail ajustes_aplicar_blob. */
  testDevicePresent = 0;
  valor[AJ_RATINGS_FONTE] = 1;
  {
    const char *blob = "{\"features\":{\"theme_settings\":{\"amoled_mode\":{\"type\":\"boolean\",\"value\":true}},\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"mdblist\"}}}}";
    for (int i = 1; i < 200; ++i) {
      allocationCount = allocationFailed = 0; failAtAllocation = i;
      int rc = ajustes_aplicar_blob(blob);
      failAtAllocation = 0;
      if (allocationFailed) { assert(rc == -1); }
      else { assert(rc >= 0 && valor[AJ_RATINGS_FONTE] == 3); break; }
      assert(i < 199);
    }
  }
  /* startup_splash_enabled (S016): the account boolean drives the device
   * splash. false disables (Desligado); true restores Padrao only from 3,
   * and never stomps the native "So esmaece"/"Direto" refinements. */
  {
    const char *des = "{\"features\":{\"layout_settings\":{\"startup_splash_enabled\":{\"type\":\"boolean\",\"value\":false}}}}";
    const char *lig = "{\"features\":{\"layout_settings\":{\"startup_splash_enabled\":{\"type\":\"boolean\",\"value\":true}}}}";
    valor[AJ_ABERTURA] = 0;
    assert(ajustes_aplicar_blob(des) >= 0 && valor[AJ_ABERTURA] == 3);
    assert(ajustes_aplicar_blob(lig) >= 0 && valor[AJ_ABERTURA] == 0);
    valor[AJ_ABERTURA] = 2;   /* Direto: true keeps the native refinement */
    assert(ajustes_aplicar_blob(lig) >= 0 && valor[AJ_ABERTURA] == 2);
    assert(ajustes_aplicar_blob(des) >= 0 && valor[AJ_ABERTURA] == 3);
    valor[AJ_ABERTURA] = 0;
    /* Wrapped shape comes from layout_settings only; a bare boolean works too. */
    assert(ajustes_aplicar_blob("{\"startup_splash_enabled\":false}") >= 0 && valor[AJ_ABERTURA] == 3);
  }
  /* Unique sizes target only decoding/merging, not unrelated allocator sites. */
  char hex[1024], blob[1400], shared[256], device[256], original[600];
  for (int k = 0; k < 257; k++) { hex[k*2]='6'; hex[k*2+1]='1'; } hex[514]=0;
  testDevicePresent = 0; allocationFailed = 0; failMallocSize = 258;
  snprintf(blob, sizeof blob, "{\"c_settings_v1\":{\"values\":{},\"store0\":\"%s\"}}", hex);
  assert(ajustes_aplicar_blob(blob) == -1 && allocationFailed && !failMallocSize);
  { char *old = dados_ler("fonteregra.txt"); assert(old && !strcmp(old, "new data")); free(old); }
  testDevicePresent = 1; allocationFailed = 0; failMallocSize = 258;
  snprintf(blob, sizeof blob, "{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file0\":\"%s\"}}}}", hex);
  assert(ajustes_aplicar_blob(blob) == -1 && allocationFailed && !failMallocSize);
  { char *old = dados_ler("player.txt"); assert(old && !strcmp(old, "new data")); free(old); }
  memcpy(shared, "linha ", 6); memset(shared+6, 's', 160); shared[166]='\n'; shared[167]=0;
  memcpy(device, "limite ", 7); memset(device+7, 'd', 180); device[187]='\n'; device[188]=0;
  snprintf(original, sizeof original, "%s%s", shared, device);
  assert(dados_gravar("fileirasui-p2.txt", original));
  for (size_t k=0; k<strlen(shared); k++) snprintf(hex+2*k, 3, "%02x", (unsigned char)shared[k]);
  testDevicePresent = 0; allocationFailed = 0; failMallocSize = strlen(shared)+strlen(device)+2;
  snprintf(blob, sizeof blob, "{\"c_settings_v1\":{\"values\":{},\"store1\":\"%s\"}}", hex);
  assert(ajustes_aplicar_blob(blob) == -1 && allocationFailed && !failMallocSize);
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, original)); free(old); }
  for (size_t k=0; k<strlen(device); k++) snprintf(hex+2*k, 3, "%02x", (unsigned char)device[k]);
  testDevicePresent = 1; allocationFailed = 0; failMallocSize = strlen(shared)+strlen(device)+2;
  snprintf(blob, sizeof blob, "{\"c_devices_v1\":{\"fixture-tv\":{\"files\":{\"file8\":\"%s\"}}}}", hex);
  assert(ajustes_aplicar_blob(blob) == -1 && allocationFailed && !failMallocSize);
  { char *old = dados_ler("fileirasui-p2.txt"); assert(old && !strcmp(old, original)); free(old); }
#endif
#endif
  puts("PASS canonical personal ratings account boundary"); return 0;
}
