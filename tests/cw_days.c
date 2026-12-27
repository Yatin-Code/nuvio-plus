// Reuse the offline account, history and provider fixtures.
#define main cw_order_main
#include "cwordem_desc.c"
#undef main
static void saveEpisode(const char *id, int season, int episode, int pct, long long ms) {
  ProgRegistro r = {0};
  snprintf(r.contentId, sizeof r.contentId, "%s", id);
  r.temporada = season; r.episodio = episode;
  r.durSeg = 3000; r.posSeg = 30 * pct; r.lastWatchedMs = ms;
  assert(prog_aplicar_remoto(&r));
}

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

  // T242: default Next Up follows the furthest completed episode.
  saveEpisode("tt100", 1, 5, 40, 800000);
  saveEpisode("tt100", 1, 2, 100, 900000);
  saveEpisode("tt100", 1, 6, 100, 700000);
  saveEpisode("tt101", 2, 1, 100, 850000);
  assert(continuarLocal(lote, CONT_MAX) == 1 && !strcmp(lote[0].imdb, "tt100:1:5"));
  saveEpisode("tt100", 2, 1, 90, 850000);
  assert(continuarLocal(lote, CONT_MAX) == 0);
  concluidoTeste = 95;
  assert(continuarLocal(lote, CONT_MAX) == 1 && !strcmp(lote[0].imdb, "tt100:2:1"));
  concluidoTeste = 90;
  saveEpisode("tt100", 1, 5, 50, 950000);
  assert(continuarLocal(lote, CONT_MAX) == 1 && !strcmp(lote[0].imdb, "tt100:1:5"));
  puts("A later completion supersedes an older resume until playback starts again");
}
