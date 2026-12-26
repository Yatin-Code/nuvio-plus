// Offline empty-state check using src/homevazio.c + src/qr.c directly
// (avoids macOS-only /Volumes TMPDIR in tests/homevazio.sh).
#include "homevazio.h"
#include "sync.h"
#include "qr.h"
#include <assert.h>
#include <stdio.h>

static int gAddons, gHasCatalog, gLoggedIn, gBuilding, gSyncCalls;
static unsigned gLastOk;
static SyncEstado gSyncState;

int addons_n(void) { return gAddons; }
int addons_tem_catalogo(int i) { (void)i; return gHasCatalog; }
int sessao_logada(void) { return gLoggedIn; }
int desc_montando(void) { return gBuilding; }
SyncEstado sync_estado(void) { return gSyncState; }
unsigned sync_ultimo_ok(void) { return gLastOk; }
int sync_manual_addons(void) { gSyncCalls++; return 1; }

int main(void) {
  SDL_Event e = {0};
  Qr q;
  assert(qr_gerar(&q, HOMEVAZIO_URL));
  assert(homevazio_ativo(0));
  gLoggedIn = 1; gSyncState = SYNC_RODANDO;
  assert(!homevazio_ativo(0));
  gSyncState = SYNC_PRONTO;
  assert(homevazio_ativo(0));
  gLastOk = 1; gSyncState = SYNC_RODANDO;
  assert(homevazio_ativo(0));
  gAddons = 1;
  assert(homevazio_ativo(0));      // stream-only addon
  assert(!homevazio_ativo(1));     // existing rows stay visible
  gBuilding = 1;
  assert(!homevazio_ativo(0));     // discovery running
  gBuilding = 0; gHasCatalog = 1;
  assert(!homevazio_ativo(0));     // catalog addon present
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN;
  assert(homevazio_evento(&e) && gSyncCalls == 1);
  e.key.repeat = 1;
  assert(homevazio_evento(&e) && gSyncCalls == 1);
  e.type = SDL_KEYUP;
  assert(homevazio_evento(&e) && gSyncCalls == 1);
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_LEFT;
  assert(!homevazio_evento(&e));
  puts("PASS home182_empty");
  return 0;
}
