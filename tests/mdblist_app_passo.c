// Offline exercise of the actual app frame hook with both providers faked.
#include "../src/app.c"
#include <assert.h>
static int ordem, authChamadas, cicloChamadas;
void mdblistauth_passo(unsigned t) { assert(t == 1234 && ordem++ == 0); authChamadas++; }
void mdblistciclo_passo(unsigned t) { assert(t == 1234 && ordem++ == 1); cicloChamadas++; }
int mdblistauth_trocar_perfil(int p) { assert(p == 7 && ordem++ == 0); authChamadas++; return 1; }
void mdblistciclo_perfil(int p) { assert(p == 7 && ordem++ == 1); cicloChamadas++; }
int main(void) {
  mdblistPassoApp(1234);
  assert(authChamadas == 1 && cicloChamadas == 1);
  ordem = 0; authChamadas = cicloChamadas = 0;
  mdblistPerfilApp(7);
  assert(authChamadas == 1 && cicloChamadas == 1);
  puts("PASS app MDBList frame and profile hooks");
  return 0;
}
