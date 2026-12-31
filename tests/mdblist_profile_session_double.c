// Actual session token and identity functions, seeded with offline fixture data.
#include "../src/sessao.c"
void test_real_session_seed(void) {
  snprintf(acesso, sizeof acesso, "fake-session-token");
  snprintf(sub, sizeof sub, "offline-profile-owner"); anonima = 0;
}
void fil_definir_perfil(int p) { (void)p; }
void fontepref_definir_perfil(int p) { (void)p; }
void legmem_definir_perfil(int p) { (void)p; }
void audiomem_definir_perfil(int p) { (void)p; }
void arteesc_definir_perfil(int p) { (void)p; }
void plugins_perfil_mudou(void) {}
void servidores_perfil_trocou(void) {}
