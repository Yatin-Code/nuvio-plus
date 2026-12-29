// Exercise the actual app callback with a fake journal and session.
#include "../src/app.c"
#include <assert.h>

static int logged = 1, writes, kicks, fakeProfile = 1, journalResult = 1;
static const char *owner = "owner-a";
int sessao_logada(void) { return logged; }
const char *sessao_usuario(void) { return owner; }
int salvos_perfil_atual(void) { return fakeProfile; }
int contapend_lista_status_escopo(const char *id, const char *type, const char *name,
    const char *poster, int status, long long ms, const char *who, int profile) {
  assert(!strcmp(id, "tt0000123") && !strcmp(type, "movie"));
  assert(!strcmp(name, "Film") && !strcmp(poster, ""));
  assert(status == SALVOS_CONCLUIDO && ms == 1234 && !strcmp(who, "owner-a"));
  assert(profile == fakeProfile);
  writes++; return journalResult;
}
void contapend_chutar(void) { kicks++; }
int main(void) {
  SalvoItem item;
  memset(&item, 0, sizeof item);
  snprintf(item.id, sizeof item.id, "tt0000123");
  snprintf(item.tipo, sizeof item.tipo, "movie");
  snprintf(item.titulo, sizeof item.titulo, "Film");
  snprintf(item.statusDono, sizeof item.statusDono, "owner-a");
  item.status = SALVOS_CONCLUIDO; item.statusMs = 1234;
  assert(statusParaConta(NULL) == -1);
  logged = 0; assert(statusParaConta(&item) == -1 && writes == 0);
  logged = 1; owner = "owner-b"; assert(statusParaConta(&item) == -1 && writes == 0);
  owner = "owner-a"; journalResult = -1;
  assert(statusParaConta(&item) == -1 && writes == 1 && kicks == 0);
  journalResult = 1; fakeProfile = 2;
  assert(statusParaConta(&item) == 1 && writes == 2 && kicks == 1);
  puts("appstatus: PASS"); return 0;
}
