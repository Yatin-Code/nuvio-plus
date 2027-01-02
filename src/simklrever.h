// AS REGRAS DE REVERTER DO SIMKL (T142/T243/S260).
//
// Porta direta de js/data/repository/simklRewatchMode.js (o SimklRewatchMode
// do Android, 595 linhas) — as decisoes PURAS, sem rede nem desenho. Os
// consumidores (o stop do player, a marcar de visto, a fila de Continuar
// assistindo) chegam nos lotes seguintes; aqui mora o que eles perguntam.
//
// O que o oficial faz, em uma frase: com o modo LIGADO e a conta pro/vip, um
// video terminado acima do limiar grava como rewatch — perguntando antes no
// modo semi-automatico (com o intervalo de 48 h entre rewatches), direto no
// automatico, e as respostas do /sync/history dizem se gravou, se foi cedo
// demais (o mesmo titulo em menos de 48 h) ou se nao gravou.
#ifndef NV_SIMKLREVER_H
#define NV_SIMKLREVER_H
#include <stddef.h>

// O ritmo do oficial (simklRewatchMode.js:7-12).
#define SR_MIN_PROGRESS_PADRAO 80   // % para o stop contar como rewatch
#define SR_MIN_PROGRESS_MIN    50
#define SR_MIN_PROGRESS_MAX    100
#define SR_INTERVALO_MS        (48LL * 60 * 60 * 1000)  // entre rewatches
#define SR_QUERY_REVER "allow_rewatch=yes"

// Os modos do ajuste (AJ_S_REVER; o simklRewatchMode do web).
#define SR_OFF             0
#define SR_SEMI_AUTOMATICO 1   // pergunta no fim do video
#define SR_AUTOMATICO      2

// O plano manda: "pro" ou "vip" (isSimklRewatchPlanEligible).
int simklrever_plano_elegivel(const char *plano);

// O limiar de conclusao do REWATCH (resolvedSimklCompletionPercent): o do
// usuario, nunca abaixo de 80; o fim REAL do conteudo (creditos) entra quando
// chega a 80+ e passa a valer ele.
int simklrever_fim_percentual(int usuario, int fimConteudo);

// O min_progress do pedido (simklMinProgressPercent): truncado, 50..100.
int simklrever_min_progress(int limiarConclusao);

// A consulta do scrobble (simklScrobbleQuery): "min_progress=N" e, gravando
// rewatch, "&allow_rewatch=yes". Devolve 1 se coube.
int simklrever_consulta_scrobble(int limiarConclusao, int gravarRever,
                                 char *dst, size_t cap);

// O STOP do player grava rewatch? (shouldRecordSimklRewatchOnStop). `acao`:
// 0 = outro evento, 1 = stop. `temSessao` = prova de reproducao (o
// hasPlaybackSession do web); `comSessaoAtiva` = ja ha sessao de rewatch
// rodando; `consentiu` = a resposta do prompt do semi-automatico.
int simklrever_gravar_no_stop(int modo, const char *plano, int acaoStop,
                              double percentual, int limiarConclusao,
                              int temSessao, int comSessaoAtiva, int consentiu);

// A MARCAR de visto grava como rewatch? (shouldRecordSimklRewatchOnMark):
// explicita ou repetida, com o modo ligado e o plano elegivel.
int simklrever_gravar_na_marca(int modo, const char *plano, int ehRepetida,
                               int explicita);

// O PROMPT do semi-automatico (shouldAskToStartSimklRewatch): no modo
// Perguntar, com o plano elegivel, o video ABAIXO do limiar da barra, a obra
// ja vista e (sem hora da marca, ou com ela) ha 48 h ou mais.
int simklrever_deve_perguntar(int modo, const char *plano, double percentual,
                              int barraPercentual, int jaVista,
                              long long marcaMs, long long agoraMs);

// O QUE O /sync/history respondeu (simklRewatchOutcome): "gravado" quando
// adicionou episodios com um status de rewatch ativo/concluido/fechado,
// "cedo" quando o primeiro status e too_soon, "nao" no resto. `episodios` e
// o added.episodes; `status` o rewatch_status do primeiro item.
int simklrever_resultado(int episodiosAdicionados, const char *status);

// --- AS CORRIDAS DE REWATCH (T243, o RewatchRunNextUpSeeds do Android) -------
// Uma CORRIDA e a posicao onde uma serie sendo revista parou: o par
// temporada/episodio da cadeia de episodios consecutivos que contem a marca
// mais recente das sessoes de rewatch ativas daquela obra.

#define SR_RUN_CHAVES 6
#define SR_RUNS_MAX 16     // as corridas em voo na fila (o teto do lote de seeds)

typedef struct {
  char conteudo[64];                 // o id canonico (imdb puro ou fonte:valor)
  char chaves[SR_RUN_CHAVES][48];    // as chaves de casamento (o web: matchKeys)
  int nChaves;
  int temporada, episodio;           // onde a corrida parou
  long long marcadoMs;               // a marca mais recente (ordena as corridas)
} SimklReverRun;

// Deriva os runs das sessoes ativas (o deriveSimklRewatchRuns do web, sobre
// os corpos de /sync/all-items/{shows,anime} com allow_rewatch=yes): filtra
// is_rewatch + rewatch_status "active", agrupa pela obra (o id canonico),
// casa o episodio mais recente com a cadeia consecutiva dele e ordena pela
// marca. Devolve quantos couberam em `runs`.
int simklrever_derivar(const char *shows, const char *anime,
                       SimklReverRun *runs, int max);

// A CORRIDA mais recente que casa o id (imdb puro ou "fonte:valor"), para o
// seed do Continuar assistindo mover para a posicao dela. 1 com `*run`.
int simklrever_run_de(const SimklReverRun *runs, int n, const char *id,
                      const SimklReverRun **run);

#endif
