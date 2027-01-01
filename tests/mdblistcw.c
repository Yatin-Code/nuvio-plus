// O nucleo puro do leitor de Continuar da fonte MDBList (mdblistcw.c), sem
// rede e sem ciclo: retrato normalizado de mentira, portoes fixos (minimo 1,
// concluido 90) e as regras do projectMdbTracking do web — so pausas, uma
// por obra, a mais nova vence ANTES dos portoes, ordenado pelo carimbo.
// O wrapper (mdblist_continuar, com o retrato do ciclo) e coberto no
// mdblistciclo.sh.
#include "../src/mdblistcw.c"
#include <assert.h>

// Stubs: os portoes da fileira ficam fixos no teste; o retrato do ciclo nao
// entra no nucleo puro.
int ajustes_cw_minimo(void) { return 1; }
int ajustes_cw_concluido(void) { return 90; }
int mdblistciclo_retrato_copiar(MdbTrackLinha **a, int *na, MdbTrackLinha **p, int *np,
                                MdbTrackDrop **d, int *nd) {
  (void)a; (void)na; (void)p; (void)np; (void)d; (void)nd; return 0;
}

static MdbTrackLinha linha(MdbTrackTipo tipo, const char *imdb, long tmdb,
                           int season, int episode, double progresso,
                           long long quando, const char *titulo) {
  MdbTrackLinha l;
  memset(&l, 0, sizeof l);
  l.tipo = tipo;
  if (imdb) snprintf(l.ids.imdb, sizeof l.ids.imdb, "%s", imdb);
  l.ids.tmdb = tmdb;
  l.season = season;
  l.episode = episode;
  l.progress = progresso;
  l.updatedAtMs = quando;
  snprintf(l.title, sizeof l.title, "%s", titulo);
  return l;
}

static int acha(const CatItem *v, int n, const char *imdb) {
  int i;
  for (i = 0; i < n; i++) if (!strcmp(v[i].imdb, imdb)) return i;
  return -1;
}

int main(void) {
  CatItem saida[8];

  // Pausas de filme e de episodio viram cartoes; historico (100%) nao entra.
  {
    MdbTrackLinha w[2], p[2];
    int n;
    w[0] = linha(MDBT_MOVIE, "tt111", 11, -1, -1, 100.0, 500, "Filme Visto");
    w[1] = linha(MDBT_EPISODE, "tt222", 22, 2, 5, 100.0, 500, "Serie Vista");
    p[0] = linha(MDBT_MOVIE, "tt333", 33, -1, -1, 45.0, 900, "Filme Pausado");
    p[1] = linha(MDBT_EPISODE, "tt222", 22, 2, 7, 30.0, 800, "Serie Pausada");
    n = mdblistcw_projetar(w, 2, p, 2, NULL, 0, saida, 8);
    assert(n == 2);
    // Mais novo primeiro.
    assert(!strcmp(saida[0].imdb, "tt333"));
    assert(!strcmp(saida[0].tipo, "movie") && saida[0].progresso == 45);
    assert(saida[0].retomadoMs == 900 && !strcmp(saida[0].titulo, "Filme Pausado"));
    assert(saida[0].tmdb == 33);
    assert(!strcmp(saida[1].imdb, "tt222:2:7"));
    assert(!strcmp(saida[1].tipo, "series") && saida[1].temporada == 2 && saida[1].episodio == 7);
    assert(acha(saida, n, "tt111") < 0 && acha(saida, n, "tt222:2:5") < 0);
  }

  // Superada por historico mais novo da MESMA chave sai (projectMdbTracking).
  {
    MdbTrackLinha w[1], p[1];
    int n;
    w[0] = linha(MDBT_EPISODE, "tt444", 44, 1, 3, 100.0, 900, "Serie");
    p[0] = linha(MDBT_EPISODE, "tt444", 44, 1, 3, 40.0, 800, "Serie");
    n = mdblistcw_projetar(w, 1, p, 1, NULL, 0, saida, 8);
    assert(n == 0);
  }

  // Historico MAIS VELHO que a pausa nao a supera (a pausa segue).
  {
    MdbTrackLinha w[1], p[1];
    int n;
    w[0] = linha(MDBT_EPISODE, "tt444", 44, 1, 3, 100.0, 500, "Serie");
    p[0] = linha(MDBT_EPISODE, "tt444", 44, 1, 3, 40.0, 800, "Serie");
    n = mdblistcw_projetar(w, 1, p, 1, NULL, 0, saida, 8);
    assert(n == 1 && !strcmp(saida[0].imdb, "tt444:1:3") && saida[0].progresso == 40);
  }

  // Dropped: a serie inteira oculta; a temporada errada nao.
  {
    MdbTrackDrop dr[2];
    MdbTrackLinha p[2];
    int n;
    dr[0].season = -1;
    snprintf(dr[0].ids.imdb, sizeof dr[0].ids.imdb, "tt555");
    dr[1].season = 4;
    snprintf(dr[1].ids.imdb, sizeof dr[1].ids.imdb, "tt666");
    p[0] = linha(MDBT_EPISODE, "tt555", 55, 1, 2, 40.0, 800, "Dropada");
    p[1] = linha(MDBT_EPISODE, "tt666", 66, 3, 2, 40.0, 800, "Outra temporada");
    n = mdblistcw_projetar(NULL, 0, p, 2, dr, 2, saida, 8);
    assert(n == 1 && !strcmp(saida[0].imdb, "tt666:3:2"));
  }

  // UMA OBRA, UM CARTAO: a pausa mais nova vence; caindo no portao (>= 90),
  // a obra sai inteira — a pausa velha NAO reaparece.
  {
    MdbTrackLinha p[2];
    int n;
    p[0] = linha(MDBT_EPISODE, "tt777", 77, 1, 9, 95.0, 900, "Serie");
    p[1] = linha(MDBT_EPISODE, "tt777", 77, 1, 5, 50.0, 800, "Serie");
    n = mdblistcw_projetar(NULL, 0, p, 2, NULL, 0, saida, 8);
    assert(n == 0);
    // E com a mais nova dentro dos portoes, fica so ela.
    p[0].progress = 55.0;
    n = mdblistcw_projetar(NULL, 0, p, 2, NULL, 0, saida, 8);
    assert(n == 1 && !strcmp(saida[0].imdb, "tt777:1:9") && saida[0].progresso == 55);
  }

  // Portoes: abaixo do minimo sai; progresso fracionado trunca como o Trakt.
  {
    MdbTrackLinha p[2];
    int n;
    p[0] = linha(MDBT_MOVIE, "tt888", 88, -1, -1, 0.4, 900, "Quase nada");
    p[1] = linha(MDBT_MOVIE, "tt999", 99, -1, -1, 45.9, 800, "Meio");
    n = mdblistcw_projetar(NULL, 0, p, 2, NULL, 0, saida, 8);
    assert(n == 1 && !strcmp(saida[0].imdb, "tt999") && saida[0].progresso == 45);
  }

  // Sem imdb, o alias tmdb vira a chave (mdbContentId), e o teto de cartoes
  // guarda o mais novo.
  {
    MdbTrackLinha p[3];
    int n;
    p[0] = linha(MDBT_MOVIE, NULL, 5, -1, -1, 40.0, 700, "So Tmdb");
    p[1] = linha(MDBT_MOVIE, "ttaa", 1, -1, -1, 40.0, 900, "Novo");
    p[2] = linha(MDBT_MOVIE, "ttbb", 2, -1, -1, 40.0, 800, "Meio");
    n = mdblistcw_projetar(NULL, 0, p, 3, NULL, 0, saida, 2);
    assert(n == 2);
    assert(!strcmp(saida[0].imdb, "ttaa") && !strcmp(saida[1].imdb, "ttbb"));
    n = mdblistcw_projetar(NULL, 0, p, 3, NULL, 0, saida, 8);
    assert(n == 3 && !strcmp(saida[2].imdb, "tmdb:5") && saida[2].tmdb == 5);
  }

  puts("PASS mdblistcw: so pausas, uma por obra, mais nova primeiro, portoes da fileira");
  return 0;
}
