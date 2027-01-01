// O "Tirar de Continuar assistindo" limpa tambem o pausado da conta MDBList,
// SO quando a fonte do "Continuar assistindo" e o MDBList
// (watchProgressRepository.removeProgress). O fio do proprio quadro nunca
// espera a rede: aqui o pthread_create de ctxmenu.c roda o trabalho NA HORA
// (inline), para o teste ver o POST sem esperar fio nenhum.
//
//   bash tests/ctxmenu_mdblist.sh
#include <pthread.h>
static int inlineRun(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg) {
  (void)t; (void)a; f(arg); return 0;   // mesmo trabalho, sem fio (deterministico)
}
#define pthread_create(t, a, f, arg) inlineRun(t, a, f, arg)
#include "../src/ctxmenu.c"
#undef pthread_create
#include <stdio.h>
#include <string.h>

// ---- borda falsa: fonte, vinculo e transporte; o ciclo e contado -----------
static int fonteFake, escopoOk = 1, statusFake = 200;
static int nEscopo, nPost, nBalde;
static char caminho[64], corpo[512];
int __wrap_ajustes_cw_fonte(void) { return fonteFake; }
int __wrap_mdblistauth_escopo(MbaEscopo *out) {
  nEscopo++;
  if (!escopoOk || !out) return 0;
  out->geracao = 3; out->perfil = 1; out->sessao = 9;
  return 1;
}
char *__wrap_mdblistrede_postar(const MbaEscopo *e, const char *caminho_,
                                const char *query, const char *json, int *status) {
  (void)e; (void)query;
  snprintf(caminho, sizeof caminho, "%s", caminho_);
  snprintf(corpo, sizeof corpo, "%s", json ? json : "");
  nPost++;
  *status = statusFake;
  return strdup("{\"action\":\"clear\",\"deleted\":true}");
}
void __wrap_mdblistciclo_invalidar_balde(const MbaEscopo *e, int a, int p, int n) {
  (void)e; (void)a; (void)p; (void)n; nBalde++;
}

#define CHECA(c, msg) do { if (!(c)) { printf("FALHOU: %s (linha %d)\n", msg, __LINE__); falhas++; } } while (0)

// ---- numeracao injetada (mdbmapea): o gate do clearProgress precisa do mapa.
// Sem isso o resolve chamaria o metaprov e a rede de verdade.
// Padrao: MESMOS numeros do lado de la (os cenarios de POST seguem valendo).
#include "../src/mdbmapea.h"
static int numeracaoSplit;
static char *metaNumeracao(const char *showId) {
  (void)showId;
  // O add-on ve duas temporadas; o split troca so o LADO DO TMDB (busca).
  return strdup("{\"videos\":["
                "{\"id\":\"x:s1e1\",\"season\":1,\"episode\":1,\"title\":\"A\",\"released\":\"2013-04-14\"},"
                "{\"id\":\"x:s2e1\",\"season\":2,\"episode\":1,\"title\":\"B\",\"released\":\"2013-06-09\"}]}");
}
static char *buscaNumeracao(const char *url, int *status) {
  if (status) *status = 200;
  if (strstr(url, "/find/"))
    return strdup("{\"tv_results\":[{\"id\":42}]}");
  if (strstr(url, "/season/"))
    return strdup("{\"episodes\":[{\"episode_number\":1,\"name\":\"N1\"}]}");
  if (numeracaoSplit)
    return strdup("{\"seasons\":[{\"season_number\":1,\"episode_count\":2}]}");
  return strdup("{\"seasons\":[{\"season_number\":1,\"episode_count\":1},"
                "{\"season_number\":2,\"episode_count\":1}]}");
}
static const char *chaveNumeracao(void) { return "chave-de-teste"; }

// O tirarremoto fica de fora da liga (como no semfio); o dobro so nao deixa o
// linker reclamar — nenhum cenario deste teste passa por ele.
void tirarremoto_executar(const char *imdb, const char *chave, int ocultar) {
  (void)imdb; (void)chave; (void)ocultar;
}

int main(void) {
  int falhas = 0;
  mdbmapea_definir_fontes(metaNumeracao, buscaNumeracao);
  mdbmapea_definir_chave(chaveNumeracao);
  // 1) Sem o MDBList na fonte do "Continuar assistindo": nem o vinculo e olhado.
  fonteFake = 0; nEscopo = nPost = 0;
  mdblistLimparEmFio("tt0000111", "movie", 0, 0);
  CHECA(nPost == 0 && nEscopo == 0, "fonte sem MDBList: nada sai");
  // 2) Filme com a fonte certa: POST /scrobble/clear com o corpo do filme.
  fonteFake = 4;
  mdblistLimparEmFio("tt0000111", "movie", 0, 0);
  CHECA(nPost == 1 && !strcmp(caminho, "/scrobble/clear"), "filme vai a /scrobble/clear");
  CHECA(!strcmp(corpo, "{\"movie\":{\"ids\":{\"imdb\":\"tt0000111\"}}}"), "corpo do filme sem temporada");
  // 3) Episodio conhecido: show com temporada e episodio.
  mdblistLimparEmFio("tt0000222", "series", 2, 5);
  CHECA(nPost == 2 && strstr(corpo, "\"show\":{") && strstr(corpo, "\"season\":2") &&
        strstr(corpo, "\"episode\":5"), "episodio sai como show/season/episode");
  // 4) Id composto do Trakt ("tt...:T:E"): a parte tt pura, episodio explicito.
  mdblistLimparEmFio("tt0000333:1:4", "series", 1, 4);
  CHECA(nPost == 3 && strstr(corpo, "\"imdb\":\"tt0000333\"}"), "id composto sai puro");
  // 5) Serie inteira SEM episodio: nada sai (o web limpa sessao por sessao);
  //    o balde de playback e invalidado para o ciclo reconciliar.
  nPost = nBalde = 0;
  mdblistLimparEmFio("tt0000444", "series", 0, 0);
  CHECA(nPost == 0 && nBalde == 1, "serie inteira: sem POST, balde invalidado");
  // 6) Sem vinculo na conta: nem o POST, nem o balde.
  escopoOk = 0; nEscopo = nPost = nBalde = 0;
  mdblistLimparEmFio("tt0000111", "movie", 0, 0);
  mdblistLimparEmFio("tt0000444", "series", 0, 0);
  CHECA(nPost == 0 && nBalde == 0, "sem vinculo: nada sai");
  // 7) Id que nao e imdb tt+digitos: nem o vinculo e olhado.
  escopoOk = 1; nEscopo = 0; nPost = 0;
  mdblistLimparEmFio("kitsu:41370", "movie", 0, 0);
  mdblistLimparEmFio("ttx", "movie", 0, 0);
  CHECA(nEscopo == 0 && nPost == 0, "id sem imdb tt+digitos: nada sai");
  // 8) 404 do servidor conta como limpo (ja nao havia pausa la).
  statusFake = 404; nPost = 0;
  mdblistLimparEmFio("tt0000111", "movie", 0, 0);
  CHECA(nPost == 1, "404 e aceite (nada a limpar la)");
  // 9) NUMERACAO remapeada: as coordenadas do add-on nunca casam as linhas do
  //    TMDB no retrato, e o web nao manda POST nenhum (clearProgress filtra
  //    snapshot.playback por videoId). O ponto de pausa fica la.
  numeracaoSplit = 1;
  mdbmapea_limpar();
  nPost = 0;
  mdblistLimparEmFio("tt0000999", "series", 2, 5);
  CHECA(nPost == 0, "numeracao remapeada: episodio nao manda POST");
  // 10) O filme NAO passa pelo gate (a sessao inteira do filme casa pelo id).
  mdblistLimparEmFio("tt0000999", "movie", 0, 0);
  CHECA(nPost == 1, "numeracao remapeada: filme continua limpando");
  // 11) De volta aos numeros iguais: o episodio limpa de novo.
  numeracaoSplit = 0;
  mdbmapea_limpar();
  mdblistLimparEmFio("tt0000999", "series", 1, 1);
  CHECA(nPost == 2, "numeros iguais: episodio limpa como sempre");
  mdbmapea_limpar();
  printf(falhas ? "ctxmenu_mdblist: %d falha(s)\n" : "ctxmenu_mdblist: ok\n", falhas);
  return falhas ? 1 : 0;
}
