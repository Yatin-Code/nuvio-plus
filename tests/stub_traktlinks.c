// So para o link dos harnesses do trakt.c que fogem da rede de verdade
// (tests/trakt_cw_vistas.sh, tests/trakt_play_corrida.sh, cw205 trakt): os
// simbolos de rede/nuvem/catalogo que trakt.c references e o harness nao
// define. Nenhuma funcao aqui pode ser chamada num teste que passa: as que
// devolvem corpo devolvem vazio, e o teste define as que interessam.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "rede.h"

// O provedorhttp.h (provedorGet) pede por aqui. Os harnesses dividem os
// corpos falsos entre rede_baixar_st (listas com status) e rede_baixar_com
// (playback/historico/progresso): tenta os dois.
char *rede_baixar_st_retry(const char *url, int segundos, const char *const *cabecalhos,
                           int *status, int *retryAfter) {
  char *corpo = rede_baixar_st(url, segundos, cabecalhos, status);
  if (corpo) {
    if (status && *status < 200) *status = 200;   // fake sem status: deu 200
    if (retryAfter) *retryAfter = 0;
    return corpo;
  }
  corpo = rede_baixar_com(url, segundos, cabecalhos);
  if (status) *status = corpo ? 200 : 0;
  if (retryAfter) *retryAfter = 0;
  return corpo;
}

char *rede_postar_st(const char *url, int segundos, const char *const *cabecalhos,
                     const char *corpo, int *status) {
  (void)url; (void)segundos; (void)cabecalhos; (void)corpo;
  if (status) *status = 0;
  {
    char *vazio = malloc(1);
    if (vazio) vazio[0] = '\0';
    return vazio;
  }
}

int rede_pedir(const RedePedido *pedido, RedeResposta *resposta) {
  (void)pedido;
  if (resposta) memset(resposta, 0, sizeof *resposta);
  return 0;
}

void rede_resposta_limpar(RedeResposta *resposta) { (void)resposta; }

const char *nuvem_trakt_cliente(void) { return "cliente-de-teste"; }

const char *cat_tipo_por_imdb(const char *imdb) { (void)imdb; return "movie"; }
