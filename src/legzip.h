// LEGENDA DENTRO DE ZIP (subtitleArchive.js do web, Android
// SubtitleDownloadBody): alguns addons servem um ZIP no lugar do .srt — e um
// pacote da temporada traz TODOS os episodios. O arquivo e lido pela
// ASSINATURA, na memoria: entra o corpo baixado, sai o par de bytes da
// legenda (a do episodio em reproducao, ou a maior). RAR/7z e ZIP64 nao sao
// suportados (o web manda o mesmo erro). Tudo limitado: 8 MB, 256 entradas,
// bomba de deflate cortada antes de inflar.
#ifndef NV_LEGZIP_H
#define NV_LEGZIP_H

#include <stddef.h>

typedef enum {
  LEGZIP_NAO_ARQUIVO = 0,   // nao comeca com assinatura de arquivo: corpo normal
  LEGZIP_OK = 1,
  LEGZIP_FORMATO   = -1,    // RAR, 7z ou ZIP64
  LEGZIP_SEM_LEGENDA = -2,  // zip sem nenhuma legenda utilizavel
  LEGZIP_GRANDE    = -3     // passou do limite de tamanho/entradas
} LegZipResultado;

// `temporada`/`episodio` < 1 = desconhecidos (cai na maior entrada).
// Devolve LEGZIP_OK e preenche `saida` (malloc, dono = quem chamou) quando
// extraiu; LEGZIP_NAO_ARQUIVO sem tocar em nada; negativo com o motivo.
int legzip_extrair(const unsigned char *dados, size_t n, int temporada, int episodio,
                   unsigned char **saida, size_t *nSaida,
                   char *nome, size_t tamNome, LegZipResultado *motivo);
#endif
