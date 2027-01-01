// Traducao de numeracao de episodios entre a lista do ADD-ON e a do PROVEDOR
// de tracking (core/tracking/episodeMapping.js, porte do Android
// TraktEpisodeMapping.kt): um anime que o TMDB lista como uma temporada pode
// ser duas ou mais para o add-on, e as marcas de visto, a retomada e o
// historico precisam do MESMO episodio dos dois lados. NUCLEO PURO: sem rede,
// sem estado global; as listas chegam prontas (quem busca sao os chamadores).
#ifndef NV_EPMAPA_H
#define NV_EPMAPA_H

#include <stddef.h>

typedef struct {
  int temporada, episodio;   // >= 1 (entradas invalidas sao descartadas)
  char titulo[160];          // "" quando nao ha
  char videoId[64];          // "" quando nao ha
  long long arMs;            // 0 = sem data de exibicao
} EmapaEp;

// "Episode 5" repetindo o numero nao casa com outro provedor
// (isUsefulEpisodeTitle sobre o titulo normalizado).
int epmapa_titulo_norm(const char *titulo, char *dst, size_t tam);
int epmapa_titulo_util(const char *tituloNorm);

// ISO-8601 estrito do web: instantes com "T" exigem zona; data solta vale
// meia-noite UTC (parseEpisodeAiredAtMs). 0 quando invalido.
long long epmapa_ar_ms(const char *valor);

// Mesmos numeros de temporada E mesma contagem por temporada
// (hasSameSeasonStructure); epmapa_mesmos_numeros so as temporadas.
int epmapa_mesma_estrutura(const EmapaEp *a, int na, const EmapaEp *b, int nb);
int epmapa_mesmos_numeros(const EmapaEp *a, int na, const EmapaEp *b, int nb);

// remapEpisodeBetweenLists: acha na FONTE o episodio pedido (videoId, ou
// temporada/episodio), e o MESMO na lista ALVO por titulo unico, senao por
// data de exibicao confirmada/ancorada, senao pela posicao. Escreve a copia
// do episodio alvo em `fora` e devolve 1; 0 quando nao acha.
int epmapa_remap(int temporadaPedida, int episodioPedida, const char *videoId,
                 const char *titulo, const EmapaEp *fonte, int nFonte,
                 const EmapaEp *alvo, int nAlvo, int prefereMesmoNumero,
                 EmapaEp *fora);

// Add-on -> provedor (scrobble, writeHistory) e o caminho de volta (marcas de
// visto, retomada). `titulo` e o pedido, quando a UI o tem.
int epmapa_addon_para_provedor(int temporadaPedida, int episodioPedida,
                               const char *videoId, const char *titulo,
                               const EmapaEp *addon, int nAddon,
                               const EmapaEp *provedor, int nProvedor,
                               int prefereMesmoNumero, EmapaEp *fora);
int epmapa_provedor_para_addon(int temporadaPedida, int episodioPedida,
                               const char *videoId, const char *titulo,
                               const EmapaEp *addon, int nAddon,
                               const EmapaEp *provedor, int nProvedor,
                               EmapaEp *fora);

#endif
