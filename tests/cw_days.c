// Reuse the offline account, history and provider fixtures.
#define main cw_order_main
#include "cwordem_desc.c"
#undef main
int main(void) {
  static CatItem lote[CONT_MAX];
  prog_definir_relogio(relogioProg);
  agoraMs = (long long)time(NULL) * 1000LL;
  fonteTeste = AJ_CWF_CONTA;
  contaSementesTeste = naoExibidosTeste = 1;
  contaBaseMs = agoraMs - 3600LL * 1000;
  contaAntigaId = "ttM";
  for (int i = 0; i < 3; ++i) {
    traktAtivoTeste = i == 1;
    simklAtivoTeste = i == 2;
    montarContinuar(lote, CONT_MAX);
    assert(cwo_conta_a_seguir("ttT:4:10"));
    assert(cwo_conta_a_seguir("ttM:1:4"));
  }
  vistoEmOutraTeste = "ttM:1:4";
  montarContinuar(lote, CONT_MAX);
  assert(!cwo_conta_a_seguir("ttM:1:4"));
  puts("Account Next Up ignores the linked provider's age limit and respects watched items");
}
