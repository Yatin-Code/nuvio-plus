// Real sync cycle, fake account and isolated disk. One read failure, then retry.
#define main syncordem_original_main
#define ajustes_aplicar_blob fixture_original_aplicar
#define ajustes_mesclar_blob fixture_original_mesclar
#include "syncordem.c"
#undef main
#undef ajustes_aplicar_blob
#undef ajustes_mesclar_blob
#include <assert.h>
static int applyCalls, mergeCalls, failApply = 1, lastProfile;
static char lastBlob[512];
unsigned long long ajustes_sync_hash(void) { return 1; }
int ajustes_aplicar_blob(const char *j) {
  assert(j && strstr(j, "player_settings"));
  applyCalls++; lastProfile = perfis_ativo();
  snprintf(lastBlob, sizeof lastBlob, "%s", j);
  return failApply ? -1 : 0;
}
int ajustes_mesclar_blob(const char *b, char **s) {
  assert(b); *s = NULL; mergeCalls++; return 0;
}
int main(int argc, char **argv) {
  modoBlob = 1; escolher(1);
  ciclo(); assert(applyCalls == 1 && mergeCalls == 0);
  if (argc > 1 && !strcmp(argv[1], "profile")) {
    assert(lastProfile == 1 && strstr(lastBlob, "\"en\""));
    ativo = 2; sync_trocar_perfil(1); legContaValor = "pt"; failApply = 0;
    ciclo(); assert(applyCalls == 2 && lastProfile == 2 && strstr(lastBlob, "\"pt\"") && mergeCalls == 0);
    puts("PASS pending restore discarded on profile switch"); return 0;
  }
  sync_proteger_ajustes_locais(); // must remain protected while restore failed
  failApply = 0;
  assert(sync_periodico(400000) == 1); ateTerminar();
  assert(applyCalls == 2 && mergeCalls == 0);
  sync_proteger_ajustes_locais(); // after success, user edits may upload
  ciclo(); assert(applyCalls == 2 && mergeCalls == 1);
  puts("PASS settings restore retry and upload guard");
  return 0;
}
