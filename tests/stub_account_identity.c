// Offline fixtures without the session transport use a fake, fixed credential.
#include "sessao.h"
#include <stdio.h>
#include <string.h>
__attribute__((weak)) int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  if (!sessao_logada() || !sessao_usuario()[0]) return 0;
  snprintf(u, nu, "%s", sessao_usuario()); snprintf(j, nj, "test-token"); return 1;
}
__attribute__((weak)) char *nuvem_rpc_com(const char *f, const char *body, const char *token, int *status) {
  (void)token; return sessao_rpc(f, body, status);
}
__attribute__((weak)) void sessao_token_recusado(const char *token) { (void)token; }
