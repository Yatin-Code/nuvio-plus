// O POSTER DE CADA TEMPORADA (S073, o rememberSeasonPoster do web).
// A resposta de /tv/<id>/season/<n> tem poster_path na raiz; o enriquecimento
// de episodios do TMDB (descoberta.c) ja pede EXATAMENTE essa resposta, entao
// guardar aqui e um parse a mais no corpo que ja chegou. Guarda so com a
// porta do TMDB ligada (ajustes_tmdb_season_posters); a EXIBICAO tem a porta
// propria do layout (ajustes_det_season_posters) — duas portas como no web.
#ifndef NV_SEASONPOSTERS_H
#define NV_SEASONPOSTERS_H
#include <stddef.h>

// Guarda/renova o poster da temporada `temporada` da serie `serie` (o id do
// TMDB). LRU pequeno: a pagina do titulo olha a temporada em foco, entao o
// recente sobra e o velho sai.
void seasonposters_guarda(long serie, int temporada, const char *url);

// O poster guardado (a URL crua do TMDB, sem o dominio — o chamador usa a
// mesma montagem de imagem dos demais). 1 com dst preenchido.
int seasonposters_ler(long serie, int temporada, char *dst, size_t cap);

// Zera (logout, troca de perfil).
void seasonposters_esquecer(void);

#endif
