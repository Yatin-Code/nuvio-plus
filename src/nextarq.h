// O NOME DO ARQUIVO DO PROXIMO EPISODIO (filenameEpisodeMatcher.js do web, que
// espelha o FilenameEpisodeMatcher do Android): avanca o token do episodio no
// nome do lancamento mantendo a ortografia — separadores ("Show.S01.E10",
// "Show S01 E 10", "Show_S01-E10"), zeros a esquerda ("S01E03" -> "S01E04",
// "1x03" -> "1x04", "01x03" -> "01x04") e a forma do token ("EP03", "E03").
// "1920x1080" nao e episodio. O Next usa isso para preferir, na lista do
// proximo episodio, o MESMO lancamento que toca agora (o web passa o nome
// esperado ao selectAutoPlayStream antes do bingeGroup).
#ifndef NV_NEXTARQ_H
#define NV_NEXTARQ_H

// Escreve em `dst` o nome com o token do episodio atual (tAtual/eAtual)
// avancado para o proximo (tProx/eProx). `tProx` < 0 mantem a temporada.
// Devolve 1 e preenche; 0 = nada a trocar (sem token, ou o token nao e o
// episodio atual — o primeiro casamento de cada padrao e o unico, como o
// exec do web).
int nextarq_construir(const char *nome, int tAtual, int eAtual,
                      int tProx, int eProx, char *dst, unsigned tam);

// O par temporada/episodio que o nome declara (os mesmos tokens que
// construir reescreve). Anime sem temporada: temporada -1. 0 = nao declara.
int nextarq_extrair(const char *nome, int *temporada, int *episodio);

// filenameMatches: os dois nomes existem e sao iguais sem caixa (espacos das
// pontas ignorados).
int nextarq_igual(const char *a, const char *b);
#endif
