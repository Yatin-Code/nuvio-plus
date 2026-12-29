// T154/T155/T156: identidade na montagem do "Continuar assistindo".
//   bash tests/cwidentidade.sh
//   SANITIZE=1 ASAN_OPTIONS=detect_leaks=0 bash tests/cwidentidade.sh
//
// T154 (watchProgressRepository #1815): o mesmo filme vindo de fontes com ids
// diferentes ("tt..." no Trakt, "tmdb:..." na conta) entra UMA vez.
// T155 (watchedIdentityContentType): filme e serie com o MESMO numero do TMDB
// (espacos numericos separados por tipo) NAO se fundem.
// T156 (watchedIdentityHotPath): a caixa do prefixo ("TMDB:1399" x "tmdb:1399")
// nao cria outra obra.
//
// Rede falsa (tests/cwordem_desc.c inclui src/descoberta.c); catalogo e
// progresso reais, sem TV.
#define main cwordem_main_original
#include "cwordem_desc.c"
#undef main
#include "../src/cwfrente.h"
#include <assert.h>

// Catalogo com os dois espacos numericos do TMDB (filme 1399 e serie 1399) e
// o filme do T154: o id do TMDB que o catalogo (moviedb_id) ja resolveu.
static void publicarCatalogo(void) {
  CatItem v[4];
  CatFileira f[1];
  memset(v, 0, sizeof v);
  memset(f, 0, sizeof f);
  snprintf(v[0].imdb, sizeof v[0].imdb, "tmdb:88888");
  snprintf(v[0].tipo, sizeof v[0].tipo, "movie");
  snprintf(v[0].titulo, sizeof v[0].titulo, "Filme Oito");
  v[0].tmdb = 88888;
  snprintf(v[0].poster, sizeof v[0].poster, "x.test/oito.jpg");
  snprintf(v[1].imdb, sizeof v[1].imdb, "tmdb:1399");
  snprintf(v[1].tipo, sizeof v[1].tipo, "movie");
  snprintf(v[1].titulo, sizeof v[1].titulo, "Filme mil trezentos e noventa e nove");
  snprintf(v[2].imdb, sizeof v[2].imdb, "tmdb:1399");
  snprintf(v[2].tipo, sizeof v[2].tipo, "series");
  snprintf(v[2].titulo, sizeof v[2].titulo, "Serie mil trezentos e noventa e nove");
  snprintf(f[0].chave, sizeof f[0].chave, "series_top");
  f[0].ini = 0; f[0].n = 3;
  cat_definir_tudo(v, 3, f, 1);
}

static void gravarRemoto(const char *id, int temp, int ep, double pos, double dur,
                         long long ms) {
  ProgRegistro r;
  memset(&r, 0, sizeof r);
  snprintf(r.contentId, sizeof r.contentId, "%s", id);
  r.temporada = ep > 0 ? temp : 0;
  r.episodio = ep;
  r.posSeg = pos; r.durSeg = dur;
  r.lastWatchedMs = ms;
  snprintf(r.tipo, sizeof r.tipo, "%s", ep > 0 ? "series" : "movie");
  prog_chave(r.chave, sizeof r.chave, r.contentId, r.temporada, r.episodio);
  assert(prog_aplicar_remoto(&r));
}

// Um "Falso" do trakt com id, tipo pelo formato do id, progresso e tmdb.
static void traktUm(const char *id, int prog, long long quando, long tmdb) {
  static Falso um[1];
  um[0] = (Falso){ {0}, 0, prog, quando, 0, tmdb };
  snprintf(um[0].id, sizeof um[0].id, "%s", id);
  tabela = um; nTabela = 1;
}

static int acharCard(const CatItem *lote, int n, const char *id, const char *tipo) {
  int i;
  for (i = 0; i < n; i++)
    if (!strcmp(lote[i].imdb, id) && !strcmp(lote[i].tipo, tipo)) return i;
  return -1;
}

static CatItem itemFrente(const char *id, const char *tipo, int progresso) {
  CatItem c;
  memset(&c, 0, sizeof c);
  snprintf(c.imdb, sizeof c.imdb, "%s", id);
  snprintf(c.tipo, sizeof c.tipo, "%s", tipo);
  c.progresso = progresso;
  return c;
}

static void testarPublicacaoImediata(void) {
  CatItem atual[3], saida[3], novo;
  int n, mudou;

  // Same prefixed ID ignores letter case, so the optimistic publish replaces
  // the existing card instead of adding a duplicate.
  atual[0] = itemFrente("tmdb:1399", "movie", 20);
  atual[1] = itemFrente("tmdb:8", "movie", 30);
  novo = itemFrente("TMDB:1399", "movie", 40);
  n = cw_frente_compor(atual, 2, &novo, saida, 3, &mudou);
  assert(n == 2 && mudou && !strcmp(saida[0].imdb, "TMDB:1399") &&
         !strcmp(saida[1].imdb, "tmdb:8"));

  // Same numeric TMDB ID in different known media spaces must stay separate.
  atual[0] = itemFrente("tmdb:1399:1:2", "", 50);
  atual[0].temporada = 1; atual[0].episodio = 2; // tipo inferred from episode
  novo = itemFrente("TMDB:1399", "movie", 40);
  n = cw_frente_compor(atual, 1, &novo, saida, 3, &mudou);
  assert(n == 2 && mudou && !strcmp(saida[0].tipo, "movie") &&
         saida[1].temporada == 1 && saida[1].episodio == 2);

  // IMDb series base detection also ignores case, preserving episode collapse.
  atual[0] = itemFrente("tt9:1:3", "series", 20);
  novo = itemFrente("TT9:1:4", "series", 40);
  n = cw_frente_compor(atual, 1, &novo, saida, 3, &mudou);
  assert(n == 1 && mudou && !strcmp(saida[0].imdb, "TT9:1:4"));
}

int main(void) {
  CatItem lote[CONT_MAX];
  int nc;
  prog_definir_relogio(relogioProg);
  agoraMs = (long long)time(NULL) * 1000LL;
  fonteTeste = 0;              // AJ_CWF_AMBAS: conta + vinculo
  concluidoTeste = 90;
  naoExibidosTeste = 0;        // as estreias do catalogo nao entram aqui
  publicarCatalogo();

  // ---- T154: tt9999999 (Trakt, mais novo) x tmdb:88888 (conta) e o MESMO filme
  traktAtivoTeste = 1;
  traktUm("tt9999999", 50, agoraMs + 5000, 88888);
  gravarRemoto("tmdb:88888", 0, 0, 1200.0, 3000.0, agoraMs);   // 40%, mais velho
  nc = montarContinuar(lote, CONT_MAX);
  if (nc != 1 || acharCard(lote, nc, "tt9999999", "movie") < 0 ||
      acharCard(lote, nc, "tmdb:88888", "movie") >= 0) {
    fprintf(stderr, "FALHA T154: %d cartoes para o mesmo filme (tt x tmdb)\n", nc);
    return 1;
  }
  if (lote[acharCard(lote, nc, "tt9999999", "movie")].progresso != 50) {
    fputs("FALHA T154: o estado mais novo nao venceu\n", stderr);
    return 1;
  }
  puts("ok  T154: tt9999999 (trakt) e tmdb:88888 (conta) sao um cartao");
  prog_invalidar();

  // ---- T155: filme e serie com o mesmo numero do TMDB ficam separados
  traktAtivoTeste = 0;
  gravarRemoto("tmdb:1399", 1, 2, 1200.0, 3000.0, agoraMs + 2000);  // serie, 40%
  gravarRemoto("tmdb:1399", 0, 0, 1500.0, 3000.0, agoraMs + 1000);  // filme, 50%
  nc = montarContinuar(lote, CONT_MAX);
  if (nc != 2 || acharCard(lote, nc, "tmdb:1399:1:2", "series") < 0 ||
      acharCard(lote, nc, "tmdb:1399", "movie") < 0) {
    fprintf(stderr, "FALHA T155: %d cartoes; filme e serie do mesmo numero fundiram\n", nc);
    return 1;
  }
  puts("ok  T155: filme e serie com o mesmo numero do TMDB nao se fundem");
  prog_invalidar();

  // ---- T155 (regressao): dois episodios da MESMA serie continuam um cartao
  gravarRemoto("tmdb:1399", 1, 2, 1200.0, 3000.0, agoraMs + 2000);
  gravarRemoto("tmdb:1399", 1, 5, 900.0, 3000.0, agoraMs + 1000);   // mais velho
  nc = montarContinuar(lote, CONT_MAX);
  if (nc != 1 || acharCard(lote, nc, "tmdb:1399:1:2", "series") < 0) {
    fprintf(stderr, "FALHA T155 regressao: %d cartoes para episodios da mesma serie\n", nc);
    return 1;
  }
  puts("ok  T155 regressao: episodios da mesma serie continuam um cartao");
  prog_invalidar();

  // ---- T156: a caixa do id do celular nao cria outra obra ("TMDB:" x "tmdb:")
  gravarRemoto("tmdb:1399", 0, 0, 1500.0, 3000.0, agoraMs + 1000);
  gravarRemoto("TMDB:1399", 0, 0, 1200.0, 3000.0, agoraMs + 2000);  // mesmo filme
  { ProgRegistro regs[4];
    if (prog_ler(regs, 4) != 1) {
      fputs("FALHA T156: o registro do celular nao fundiu com o local\n", stderr);
      return 1;
    } }
  nc = montarContinuar(lote, CONT_MAX);
  { int i = acharCard(lote, nc, "TMDB:1399", "movie");
    if (nc != 1 || i < 0) {
      fprintf(stderr, "FALHA T156: %d cartoes para o mesmo filme em caixas diferentes\n", nc);
      return 1;
    }
    if (strcmp(lote[i].titulo, "Filme mil trezentos e noventa e nove")) {
      fprintf(stderr, "FALHA T156: id com caixa diferente perdeu metadados do catalogo: '%s'\n", lote[i].titulo);
      return 1;
    }
  }
  if (nc != 1) {
    fprintf(stderr, "FALHA T156: %d cartoes para o mesmo filme em caixas diferentes\n", nc);
    return 1;
  }
  puts("ok  T156: TMDB:1399 do celular e o mesmo filme de tmdb:1399");
  prog_invalidar();

  // ---- T156: o mesmo filme com caixa diferente no vinculo tambem funde
  traktAtivoTeste = 1;
  traktUm("TT1", 30, agoraMs + 5000, 0);
  gravarRemoto("tt1", 0, 0, 1500.0, 3000.0, agoraMs);              // 50%, mais velho
  nc = montarContinuar(lote, CONT_MAX);
  if (nc != 1 || acharCard(lote, nc, "TT1", "movie") < 0 ||
      acharCard(lote, nc, "tt1", "movie") >= 0) {
    fprintf(stderr, "FALHA T156: %d cartoes para TT1 x tt1\n", nc);
    return 1;
  }
  puts("ok  T156: TT1 do vinculo e o mesmo filme de tt1");

  testarPublicacaoImediata();
  puts("ok  T155/T156: publicacao imediata respeita caixa e tipo");

  puts("cwidentidade: tudo ok");
  return 0;
}
