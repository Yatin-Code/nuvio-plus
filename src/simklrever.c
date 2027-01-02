#include "simklrever.h"
#include "js.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

// Fim de um texto JSON com aspas (o \\" escapado nao fecha).
static const char *fimDoTexto(const char *p, const char *fim) {
  p++;
  while (p < fim && *p) {
    if (*p == '\\') { p += 2; continue; }
    if (*p == '"') return p;
    p++;
  }
  return NULL;
}

// O objeto `chave` da raiz — a mesma regra do objetoRaiz do simkl.c (o valor
// tem de ser objeto; "next_to_watch": null nao vale). Local: o de la e
// estatico, e este modulo e de proposito so com js.c de Paradeiro.
static int objetoRaiz(const char *ini, const char *fim, const char *chave,
                      const char **oi, const char **of) {
  const char *p;
  size_t nChave;
  int prof = 0;
  if (!ini || !chave) return 0;
  if (!fim) fim = ini + strlen(ini);
  nChave = strlen(chave);
  for (p = ini; p < fim && *p; p++) {
    if (*p == '"') {
      const char *ini2 = p + 1;
      const char *q = fimDoTexto(p, fim);
      if (!q) return 0;
      if (prof == 1 && (size_t)(q - ini2) == nChave &&
          !strncmp(ini2, chave, nChave)) {
        const char *v = q + 1;
        while (v < fim && (*v == ' ' || *v == ':')) v++;
        if (v < fim && *v == '{') { *oi = v; *of = js_fim(v); return 1; }
        p = q;
        continue;
      }
      p = q;
      continue;
    }
    if (*p == '{' || *p == '[') prof++;
    else if (*p == '}' || *p == ']') { prof--; if (prof <= 0) break; }
  }
  return 0;
}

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

// --- AS CORRIDAS (T243: deriveSimklRewatchRuns + RewatchRunNextUpSeeds) ------

// O "chave":literal cru (o js_num recusa booleano de proposito — "o caractere
// apos a chave ser digito/sinal"). A busca e textual DENTRO da faixa da
// entrada; um "is_rewatch" de outra sessao nunca mora dentro da entrada de
// uma sessao (os objetos se separam no passeio de quem chama).
static int valorLiteral(const char *ini, const char *fim, const char *chave,
                        const char *literal) {
  char padrao[48];
  const char *p;
  if (!ini || !chave) return 0;
  snprintf(padrao, sizeof padrao, "\"%s\":%s", chave, literal);
  p = ini;
  while ((p = strstr(p, padrao)) != NULL) {
    if (p < fim) return 1;
    p++;
  }
  return 0;
}

// Sessao de rewatch ATIVA (isRunningRewatchSession): is_rewatch true e
// rewatch_status "active".
static int sessaoAtiva(const char *ini, const char *fim) {
  char st[24];
  if (!valorLiteral(ini, fim, "is_rewatch", "true")) return 0;
  if (!js_texto_raiz_em(ini, fim, "rewatch_status", st, sizeof st)) return 0;
  return !strcasecmp(st, "active");
}

// O id CANONICO da obra (canonicalRewatchContentId): anime com mal/kitsu/anidb
// segue a preferencia (a daqui: mal, kitsu, anidb); imdb quando ha; senao o
// primeiro id que exista, "fonte:valor".
static void idCanonico(const char *oi, const char *of, char *dst, size_t cap) {
  const char *ii, *ifim;
  static const char *const animeId[] = { "mal", "kitsu", "anidb" };
  static const char *const demais[] = { "tmdb", "tvdb", "mal", "anidb", "anilist", "kitsu", "simkl" };
  size_t i;
  dst[0] = 0;
  if (!objetoRaiz(oi, of, "ids", &ii, &ifim)) return;
  for (i = 0; i < 3; i++) {
    long id = (long)js_num(ii, ifim, animeId[i], 0.0);
    if (id > 0) { snprintf(dst, cap, "%s:%ld", animeId[i], id); return; }
  }
  { char imdb[32];
    if (js_texto(ii, ifim, "imdb", imdb, sizeof imdb) && imdb[0]) {
      snprintf(dst, cap, "%s", imdb);
      return;
    } }
  for (i = 0; i < 7 && !dst[0]; i++) {
    long id = (long)js_num(ii, ifim, demais[i], 0.0);
    if (id > 0) snprintf(dst, cap, "%s:%ld", demais[i], id);
  }
  if (!dst[0] && js_tem(ii, ifim, "simkl_id")) {
    long id = (long)js_num(ii, ifim, "simkl_id", 0.0);
    if (id > 0) snprintf(dst, cap, "simkl:%ld", id);
  }
}

// As chaves de casamento (rewatchMatchKeys): o canonico + os ids presentes.
static void chavesDaObra(const char *oi, const char *of, const char *canonico,
                         SimklReverRun *run) {
  static const char *const fontes[] = { "imdb", "tmdb", "tvdb", "simkl", "simkl_id", "mal", "kitsu", "anidb", "anilist" };
  const char *ii, *ifim;
  size_t f;
  run->nChaves = 0;
  snprintf(run->chaves[run->nChaves++], sizeof run->chaves[0], "%s", canonico);
  if (!objetoRaiz(oi, of, "ids", &ii, &ifim)) return;
  for (f = 0; f < 9 && run->nChaves < SR_RUN_CHAVES; f++) {
    if (!strcmp(fontes[f], "imdb")) {
      char imdb[32];
      if (js_texto(ii, ifim, "imdb", imdb, sizeof imdb) && imdb[0] &&
          strcmp(imdb, canonico))
        snprintf(run->chaves[run->nChaves++], sizeof run->chaves[0], "%s", imdb);
      continue;
    }
    { long id = (long)js_num(ii, ifim, fontes[f], 0.0);
      char chave[48];
      if (id > 0) {
        snprintf(chave, sizeof chave, "%s:%ld",
                 strcmp(fontes[f], "simkl_id") ? fontes[f] : "simkl", id);
        if (strcmp(chave, canonico) && run->nChaves < SR_RUN_CHAVES)
          snprintf(run->chaves[run->nChaves++], sizeof run->chaves[0], "%s", chave);
      } }
  }
}

// O EPISODIO da marca mais recente da sessao (newestPerEpisode sobre
// catalogueRewatchedEpisodes, com o mapeamento tvdb). Devolve o par e a hora.
static int episodioMaisRecente(const char *ini, const char *fim,
                               int *temporada, int *episodio, long long *quando) {
  const char *si, *sf, *ei, *ef;
  long long melhor = 0;
  int t = 0, e = 0, achou = 0;
  if (!js_array(ini, fim, "seasons")) return 0;
  for (si = js_array(ini, fim, "seasons"); si && *si == '{'; si = js_prox(js_fim(si))) {
    int numero = (int)js_num(si, js_fim(si), "number", 0.0);
    for (ei = js_array(si, js_fim(si), "episodes"); ei && *ei == '{';
         ei = js_prox(js_fim(ei))) {
      int et = numero, ee = (int)js_num(ei, js_fim(ei), "number", 0.0);
      long long quando;
      char texto[40] = "";
      { const char *ti, *tf;
        if (objetoRaiz(ei, js_fim(ei), "tvdb", &ti, &tf)) {
          int ts = (int)js_num(ti, tf, "season", 0.0);
          int te = (int)js_num(ti, tf, "episode", 0.0);
          if (ts > 0 && te > 0) { et = ts; ee = te; }
        } }
      if (js_texto(ei, js_fim(ei), "watched_at", texto, sizeof texto) && texto[0])
        quando = js_ms_iso(texto);
      else
        quando = 0;
      if (quando > melhor || !achou) {
        melhor = quando; t = et; e = ee; achou = 1;
      } else if (quando == melhor && achou && (et > t || (et == t && ee > e))) {
        t = et; e = ee;
      }
    }
  }
  if (!achou) return 0;
  *temporada = t; *episodio = e; *quando = melhor;
  return 1;
}

int simklrever_derivar(const char *shows, const char *anime,
                       SimklReverRun *runs, int max) {
  int n = 0;
  const char *fonte[2] = { shows, anime };
  const char *raiz[2] = { "shows", "anime" };
  int f;
  if (!runs || max < 1) return 0;
  for (f = 0; f < 2; f++) {
    const char *p, *oi, *of;
    if (!fonte[f]) continue;
    for (p = js_array(fonte[f], NULL, raiz[f]); p && *p == '{'; p = js_prox(js_fim(p))) {
      const char *fim = js_fim(p), *media, *mediaFim;
      char canonico[64];
      long long marcadoMs = 0;
      int temporada = 0, episodio = 0, j, achouGrupo = -1;
      if (!sessaoAtiva(p, fim)) continue;
      // O objeto da obra (show/anime) com os ids.
      if (!(objetoRaiz(p, fim, "show", &media, &mediaFim) ||
            objetoRaiz(p, fim, "anime", &media, &mediaFim) ||
            objetoRaiz(p, fim, "movie", &media, &mediaFim)))
        continue;
      idCanonico(media, mediaFim, canonico, sizeof canonico);
      if (!canonico[0]) continue;
      if (!episodioMaisRecente(p, fim, &temporada, &episodio, &marcadoMs)) continue;
      if (temporada <= 0 || episodio <= 0) continue;   // o web recusa par invalido
      for (j = 0; j < n && achouGrupo < 0; j++)
        if (!strcmp(runs[j].conteudo, canonico)) achouGrupo = j;
      if (achouGrupo >= 0) {
        // Duas sessoes ativas da mesma obra: a marca mais recente manda.
        SimklReverRun *r = &runs[achouGrupo];
        if (marcadoMs > r->marcadoMs) {
          r->temporada = temporada; r->episodio = episodio; r->marcadoMs = marcadoMs;
        }
        continue;
      }
      if (n >= max) continue;
      memset(&runs[n], 0, sizeof runs[n]);
      snprintf(runs[n].conteudo, sizeof runs[n].conteudo, "%s", canonico);
      chavesDaObra(media, mediaFim, canonico, &runs[n]);
      runs[n].temporada = temporada; runs[n].episodio = episodio;
      runs[n].marcadoMs = marcadoMs;
      n++;
    }
  }
  // A ordem do web: a marca mais recente primeiro.
  { int i, j;
    for (i = 1; i < n; i++) {
      SimklReverRun r = runs[i];
      for (j = i - 1; j >= 0 && runs[j].marcadoMs < r.marcadoMs; j--) runs[j + 1] = runs[j];
      runs[j + 1] = r;
    } }
  return n;
}

int simklrever_run_de(const SimklReverRun *runs, int n, const char *id,
                      const SimklReverRun **run) {
  int i, j;
  if (!id || !id[0] || !runs || n < 1) return 0;
  for (i = 0; i < n; i++) {
    if (!strcasecmp(runs[i].conteudo, id)) { if (run) *run = &runs[i]; return 1; }
    for (j = 0; j < runs[i].nChaves; j++)
      if (!strcasecmp(runs[i].chaves[j], id)) { if (run) *run = &runs[i]; return 1; }
  }
  return 0;
}
