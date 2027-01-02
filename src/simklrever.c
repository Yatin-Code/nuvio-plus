#include "simklrever.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

int simklrever_plano_elegivel(const char *plano) {
  if (!plano) return 0;
  return !strcasecmp(plano, "pro") || !strcasecmp(plano, "vip");
}

int simklrever_fim_percentual(int usuario, int fimConteudo) {
  int limiar = usuario >= SR_MIN_PROGRESS_PADRAO ? usuario : SR_MIN_PROGRESS_PADRAO;
  // O fim REAL do conteudo so substitui o do usuario quando ele mesmo chega
  // ao piso de 80 (resolvedSimklCompletionPercent): fim abaixo disso nao
  // rebaixa o limiar de quem assiste de novo.
  if (fimConteudo >= SR_MIN_PROGRESS_PADRAO && fimConteudo > limiar)
    return fimConteudo;
  return limiar;
}

int simklrever_min_progress(int limiarConclusao) {
  if (limiarConclusao < SR_MIN_PROGRESS_MIN) return SR_MIN_PROGRESS_MIN;
  if (limiarConclusao > SR_MIN_PROGRESS_MAX) return SR_MIN_PROGRESS_MAX;
  return limiarConclusao;
}

int simklrever_consulta_scrobble(int limiarConclusao, int gravarRever,
                                 char *dst, size_t cap) {
  if (!dst || !cap) return 0;
  if (gravarRever)
    snprintf(dst, cap, "min_progress=%d&" SR_QUERY_REVER,
             simklrever_min_progress(limiarConclusao));
  else
    snprintf(dst, cap, "min_progress=%d", simklrever_min_progress(limiarConclusao));
  return 1;
}

int simklrever_gravar_no_stop(int modo, const char *plano, int acaoStop,
                              double percentual, int limiarConclusao,
                              int temSessao, int comSessaoAtiva, int consentiu) {
  if (modo == SR_OFF) return 0;
  if (!simklrever_plano_elegivel(plano)) return 0;
  if (!acaoStop) return 0;
  if (!temSessao) return 0;
  if (percentual < (double)limiarConclusao) return 0;
  if (modo == SR_AUTOMATICO) return 1;
  return comSessaoAtiva || consentiu;
}

int simklrever_gravar_na_marca(int modo, const char *plano, int ehRepetida,
                               int explicita) {
  if (!(explicita || ehRepetida)) return 0;
  if (modo == SR_OFF) return 0;
  return simklrever_plano_elegivel(plano);
}

int simklrever_deve_perguntar(int modo, const char *plano, double percentual,
                              int barraPercentual, int jaVista,
                              long long marcaMs, long long agoraMs) {
  if (modo != SR_SEMI_AUTOMATICO) return 0;
  if (!simklrever_plano_elegivel(plano)) return 0;
  if (percentual >= (double)barraPercentual) return 0;
  if (!jaVista) return 0;
  // Sem hora da marca (o web com watchedAtEpochMs null) PERGUNTA; com ela, o
  // intervalo de 48 h entre rewatches decide (SIMKL_REWATCH_MIN_GAP_MS).
  if (marcaMs == 0) return 1;
  return agoraMs - marcaMs >= SR_INTERVALO_MS;
}

int simklrever_resultado(int episodiosAdicionados, const char *status) {
  // O web le added.statuses[].response.rewatch_status e added.episodes
  // (simklRewatchOutcome): dentro do intervalo de 48 h a resposta pode still
  // ecoar a sessao ativa, e o que decide e o episodios > 0 com um status de
  // rewatch (active/completed/closed). too_soon e o "cedo".
  if (episodiosAdicionados > 0 && status &&
      (!strcasecmp(status, "active") || !strcasecmp(status, "completed") ||
       !strcasecmp(status, "closed")))
    return 1;                       // gravado
  if (status && !strcasecmp(status, "too_soon")) return 2;   // cedo
  return 0;                         // nao gravado
}
