// SELO DE STATUS DO DESTAQUE (T267).
//
// O web combina a classificacao etaria com o STATUS da obra ("Ended",
// "Returning Series", "Released"...) num so selo com um traço no meio
// (home-modern-hero-badge-combined; homeHeroBadges.test.mjs). O status mora
// na ficha do TMDB (tmdbMetadataServiceMethods-01-fetch-enrichment.js:141,
// data.status) e so chega ao heroi pelo enriquecimento de foco
// (homeScreenMethods-11-enrich-current-hero-async.js, tmdbPatch sob
// tmdb_use_details) — o catalogo e o Cinemeta de fileira NAO trazem status.
//
// Aqui o mesmo dado, na mesma porta: o ajuste "Ficha tecnica" do TMDB deixa
// pedir; um fio unico (o padrao do trailer do destaque, extras.c) resolve o
// id do TMDB e le so o "status" da raiz da resposta. A tabela de rotulos e a
// do web (statusKeys em build-hero-display-model.js:158-170), com o rotulo
// por TIPO de obra que o i18n do web usa (series_status_*/movie_status_*) —
// "Encerrada" para serie, "Encerrado" para filme. Status que a tabela nao
// conhece sai como veio (o fallback do web), em caixa alta.
#ifndef NV_HEROSTATUS_H
#define NV_HEROSTATUS_H
#include <stddef.h>

// Pede o status do TMDB para o titulo `imdb` (serie != 0 = tv). Dedup por
// titulo: vivo, ja no cache ou dentro da janela de retry nao repete. Gate:
// desc_chave_tmdb() + ajustes_tmdb_ficha(), a mesma porta do enriquecimento
// de ficha — desligado, nada sai daqui. Pode chamar todo quadro.
void herostatus_pedir(const char *imdb, int serie, long tmdbId);

// Rotulo em CAIXA ALTA pronto para o selo, do cache ("" e 0 quando nao ha
// status ainda). Traduz e poe em maiusculas aqui, como o web faz
// (statusBadge = i18n(...).toUpperCase()), entao troca de idioma na hora.
int herostatus_obter(const char *imdb, int serie, char *dst, size_t cap);

// A tabela do web: status cru -> chave em portugues do rotulo (a chave das
// tabelas de idioma), NULL quando desconhecida (quem chama usa o proprio raw).
// Publica para o teste; o fio e o desenho passam por aqui tambem.
const char *herostatus_chave(const char *raw, int serie);

// "status" da RAIZ da resposta do TMDB (js_texto_raiz: as temporadas de uma
// serie carregam objetos seus; nenhum tem status, mas a raiz e a regra).
// 1 se achou e nao veio vazio.
int herostatus_parse(const char *corpo, char *dst, size_t tam);

// Guarda o status cru no cache (o fio publica; o teste pre-cheia).
void herostatus_publicar(const char *imdb, int serie, const char *raw);

#endif
