// O nome do arquivo do proximo episodio (src/nextarq.c) contra a matriz do
// teste de referencia (reference/js/core/streams/filenameEpisodeMatcher.test.mjs):
// sxe com espacamento/separadores, cross evitando 1920x1080, EP03/E03, extracao
// e comparacao sem caixa. Sem rede.
#include "../src/nextarq.c"

static int falhas;
static void confere(int ok, const char *oque, const char *obtido, const char *esperado) {
  printf("  %-58s %s\n", oque, ok ? "ok" : "FALHOU");
  if (!ok) {
    falhas++;
    printf("      obtido:    %s\n      esperado: %s\n", obtido ? obtido : "(null)",
           esperado ? esperado : "(null)");
  }
}

static void igual(const char *nome, int tA, int eA, int tP, int eP, const char *esperado) {
  char saida[256];
  int ok = nextarq_construir(nome, tA, eA, tP, eP, saida, sizeof saida);
  if (!esperado) confere(!ok, nome, ok ? saida : NULL, NULL);
  else confere(ok && !strcmp(saida, esperado), nome, ok ? saida : NULL, esperado);
}

static void par(const char *nome, int t, int e) {
  int tg = -99, eg = -99, ok = nextarq_extrair(nome, &tg, &eg);
  char msg[160], obt[40], esp[40];
  snprintf(msg, sizeof msg, "extrair(%s)", nome);
  snprintf(obt, sizeof obt, "%d/%d", ok ? tg : 0, ok ? eg : 0);
  snprintf(esp, sizeof esp, "%d/%d", t, e);
  confere(ok && tg == t && eg == e, msg, obt, esp);
}

static void parNulo(const char *nome) {
  int tg = -99, eg = -99;
  char msg[160];
  snprintf(msg, sizeof msg, "extrair(%s) = nada", nome);
  confere(!nextarq_extrair(nome, &tg, &eg), msg, "casou", "nada");
}

static void mesmoNome(const char *a, const char *b, int esperado) {
  char msg[200];
  snprintf(msg, sizeof msg, "igual(%s, %s) = %d", a ? a : "(null)", b ? b : "(null)", esperado);
  confere(nextarq_igual(a, b) == esperado, msg, "?", "?");
}

int main(void) {
  printf("-- nextarq (o nome do proximo episodio)\n");

  // sxe avanca e mantem o zero a esquerda
  igual("Show.Name.S01E03.1080p.mkv", 1, 3, 1, 4, "Show.Name.S01E04.1080p.mkv");
  igual("Show.Name.S01E12.1080p.mkv", 1, 12, 2, 1, "Show.Name.S02E01.1080p.mkv");
  igual("show.s01e03.web.mkv", 1, 3, 1, 4, "show.s01e04.web.mkv");
  igual("Show.S1E3.mkv", 1, 3, 1, 4, "Show.S1E4.mkv");

  // sxe mantem o espacamento entre as partes
  igual("Show S01 E10.mkv", 1, 10, 2, 1, "Show S02 E01.mkv");
  igual("Show.S01 E10.mkv", 1, 10, 1, 11, "Show.S01 E11.mkv");
  igual("Show S01E 10.mkv", 1, 10, 2, 1, "Show S02E 01.mkv");
  igual("Show S01 E 10.mkv", 1, 10, 2, 1, "Show S02 E 01.mkv");

  // sxe reconhece ponto, traco e sublinhado
  igual("Show.S01.E10.1080p.mkv", 1, 10, 2, 1, "Show.S02.E01.1080p.mkv");
  igual("Show.S01.E10.1080p.mkv", 1, 10, 1, 11, "Show.S01.E11.1080p.mkv");
  igual("Show_S01-E10.mkv", 1, 10, 2, 1, "Show_S02-E01.mkv");
  igual("Show.2024.S01.E10.mkv", 1, 10, 2, 1, "Show.2024.S02.E01.mkv");

  // cross mantem o x; 1920x1080 nao e episodio
  igual("Show.1x03.DVDRip.mkv", 1, 3, 1, 4, "Show.1x04.DVDRip.mkv");
  igual("Show.01x03.DVDRip.mkv", 1, 3, 1, 4, "Show.01x04.DVDRip.mkv");
  igual("Movie.1920x1080.BluRay.mkv", 1920, 1080, 1920, 1081, NULL);

  // so episodio mantem o separador e a forma do token
  igual("Anime.EP03.720p.mkv", -1, 3, -1, 4, "Anime.EP04.720p.mkv");
  igual("Anime.EP.03.720p.mkv", -1, 3, -1, 4, "Anime.EP.04.720p.mkv");
  igual("Show.E03.mkv", -1, 3, -1, 4, "Show.E04.mkv");

  // nomes sem nada a ver ficam de fora
  igual("The.Matrix.1999.2160p.mkv", -1, 0, -1, 0, NULL);
  igual("Show.S01E05.mkv", 1, 3, 1, 4, NULL);
  igual("", 1, 3, 1, 4, NULL);

  // extrair le os mesmos tokens que construir reescreve
  par("Show.S02E05.1080p.mkv", 2, 5);
  par("Show.S01.E10.1080p.mkv", 1, 10);
  par("Show S01 E10.mkv", 1, 10);
  par("Show.1x03.DVDRip.mkv", 1, 3);
  par("Anime.EP.03.720p.mkv", -1, 3);
  parNulo("The.Matrix.1999.mkv");
  parNulo("Movie.1920x1080.mkv");

  // o nome esperado reutiliza o lancamento atual (expectedEpisodeFilename)
  igual("Show S01 E10.mkv", 1, 10, 2, 1, "Show S02 E01.mkv");
  igual("Show.S01.E10.1080p.mkv", 1, 10, 2, 1, "Show.S02.E01.1080p.mkv");
  igual("Show.S01E10.mkv", 1, 10, 1, 11, "Show.S01E11.mkv");

  // comparacao sem caixa
  mesmoNome("Show.S01E04.mkv", "show.s01e04.mkv", 1);
  mesmoNome("", "show.mkv", 0);
  mesmoNome("show.mkv", NULL, 0);

  // bordas do native: episodio que cresce de digitos e token colado
  igual("Show.S01E99.mkv", 1, 99, 1, 100, "Show.S01E100.mkv");
  igual("Show.S01E05.1x06.mkv", 1, 5, 1, 6, "Show.S01E06.1x06.mkv");
  igual("[SubsPlease] Show - 05 (1080p) [ABCD1234].mkv", -1, 5, -1, 6, NULL);

  if (falhas) { printf("nextarq: %d FALHAS\n", falhas); return 1; }
  puts("nextarq: ok");
  return 0;
}
