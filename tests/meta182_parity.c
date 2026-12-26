// META 1.8.2: paridade do calendario (T014/T127) e do payload de colecoes
// (T109), sem rede e sem tela.
//
//   bash tests/meta182_parity.sh
//
// Inclui src/agenda.c de proposito (como tests/agenda.c faz): `serieDe` e
// estatica, e e a funcao sob teste. O .sh compila todo o resto.
//
// TRES COISAS EM JULGAMENTO:
//
//   1. IDENTIDADE DA SERIE (T014/T127, "alternate-ID deduplication"). A regra
//      do app e a do idbase.h: id do IMDb corta no primeiro ':', todo outro
//      ("kitsu:41370:5") corta no SEGUNDO — progresso.c ja segue, e o corte
//      antigo da agenda reduzia todo anime a "kitsu", colando series
//      distintas na mesma linha. O web recorta igual (videoSeriesId em
//      core/tracking/libraryEntryFilters.js).
//
//   2. ORDEM DA MONTAGEM (T014, "recent history priority under capacity
//      pressure"). No oficial (calendarTargets.js) o historico recente vem
//      ANTES da biblioteca, e o historico antigo ("sementes") DEPOIS. Antes
//      da correcao a biblioteca enchia o teto (AG_MAX) e a serie que o dono
//      esta assistindo ficava fora do calendario.
//
//   3. FONTES DA PASTA (T109, collectionsStore.js getCollectionFolderSources):
//      `sources` vazio (ou ausente) cai para `catalogSources` — o formato
//      legado que o payload exportado ainda carrega. O nativo ja fazia isso;
//      o teste pinia a regra para ela nao se perder.
//
// ONDE ESTE TESTE ESCREVE: o .sh exporta NUVIO_DADOS para uma pasta
// temporaria e a primeira conferencia e que dados_dir() e EXATAMENTE ela —
// o mesmo guarda-corpo de tests/agenda.c, depois de um teste deste
// repositorio ter sobrescrito os dados reais do dono.
#include "../src/agenda.c"
#include <assert.h>
#include <unistd.h>

static int falhas = 0;
#define CONFERE(c, ...) do { if (!(c)) { falhas++; printf("FALHA: " __VA_ARGS__); printf("\n"); } } while (0)

// --- catalogo de teste -------------------------------------------------------
// `q` series salvas (naLista), ids "ttSALVA<i>". Montar enche o teto (AG_MAX)
// com elas nos casos de pressao.
static void semearSalvos(int q) {
  CatItem *itens = calloc((size_t)q, sizeof *itens);
  int i;
  assert(itens);
  for (i = 0; i < q; i++) {
    snprintf(itens[i].imdb, sizeof itens[i].imdb, "ttSALVA%d", i);
    snprintf(itens[i].titulo, sizeof itens[i].titulo, "Salva %d", i);
    snprintf(itens[i].tipo, sizeof itens[i].tipo, "series");
    itens[i].naLista = 1;
  }
  cat_definir_tudo(itens, q, NULL, 0);
  free(itens);
}

// Uma linha de progresso com instante propio. `idadeDias` < 0 usa
// prog_gravar_local (agora); senao aplica uma linha remota com lastWatchedMs
// de ha tanto tempo — o unico caminho publico para um registro VELHO de
// verdade, e o mesmo que o sync usa.
static void registrarProgresso(const char *id, int idadeDias) {
  if (idadeDias < 0) {
    prog_gravar_local(id, 1, 1, 100.0, 200.0, 1);
    return;
  }
  ProgRegistro r;
  memset(&r, 0, sizeof r);
  snprintf(r.contentId, sizeof r.contentId, "%s", id);
  snprintf(r.tipo, sizeof r.tipo, "series");
  r.temporada = 1; r.episodio = 1;
  r.posSeg = 100.0; r.durSeg = 200.0;
  r.lastWatchedMs = (long long)time(NULL) * 1000LL
                    - (long long)idadeDias * 24LL * 3600LL * 1000LL;
  if (idadeDias == 0) r.lastWatchedMs = 0;
  assert(prog_aplicar_remoto(&r));
}

static int listaTem(const char *id) {
  int i;
  for (i = 0; i < agenda_n(); i++) {
    const AgItem *it = agenda_lista(i);
    if (it && !strcmp(it->imdb, id)) return 1;
  }
  return 0;
}

static void limparProgresso(void) {
  ProgRegistro regs[PROG_MAX];
  int q = prog_ler(regs, PROG_MAX), k;
  for (k = 0; k < q; k++) prog_remover(regs[k].chave);
}

int main(void) {
  const char *dirEsperado = getenv("NUVIO_DADOS");
  char id[24];

  dados_iniciar(".");
  if (!dirEsperado || !dirEsperado[0]) {
    printf("FALHA: NUVIO_DADOS nao esta definida. Rode por tests/meta182_parity.sh.\n");
    return 1;
  }
  if (strcmp(dados_dir(), dirEsperado)) {
    printf("FALHA: dados_dir() e [%s], esperado [%s]. Abortando ANTES de escrever.\n",
           dados_dir(), dirEsperado);
    return 1;
  }
  agenda_definir_hoje("2026-09-16");

  // =========================================================================
  // 1. IDENTIDADE DA SERIE (T014/T127)
  // =========================================================================
  // O episodio composto do IMDb continua cortando no primeiro ':'...
  serieDe(id, sizeof id, "tt123:4:9");
  CONFERE(!strcmp(id, "tt123"), "episodio do IMDb corta no primeiro ':': [%s]", id);
  serieDe(id, sizeof id, "tt0944947");
  CONFERE(!strcmp(id, "tt0944947"), "id simples passa inteiro: [%s]", id);
  // ...e o id de NAMESPACE nao vira so o prefixo: duas series do mesmo addon
  // de anime sao series DIFERENTES ("kitsu:41370 virava kitsu", idbase.h).
  serieDe(id, sizeof id, "kitsu:41370:5");
  CONFERE(!strcmp(id, "kitsu:41370"), "episodio kitsu corta no segundo ':': [%s]", id);
  serieDe(id, sizeof id, "kitsu:41370");
  CONFERE(!strcmp(id, "kitsu:41370"), "serie kitsu inteira: [%s]", id);
  serieDe(id, sizeof id, "tmdb:t1399");
  CONFERE(!strcmp(id, "tmdb:t1399"), "id tmdb inteiro: [%s]", id);
  serieDe(id, sizeof id, "mal:63292:1");
  CONFERE(!strcmp(id, "mal:63292"), "id mal corta no segundo ':': [%s]", id);
  serieDe(id, sizeof id, NULL);
  CONFERE(id[0] == 0, "NULL nao inventa id");

  // E a lista montada nao colapsa duas series do mesmo addon: com o corte
  // antigo as duas viravam "kitsu" e a segunda era engolida por jaNaLista.
  limparProgresso();
  cat_definir_tudo(NULL, 0, NULL, 0);
  registrarProgresso("kitsu:41370:5", -1);
  registrarProgresso("kitsu:9:1", -1);
  registrarProgresso("tt7441658:1:2", -1);
  agenda_montar();
  CONFERE(listaTem("kitsu:41370"), "kitsu:41370 na lista");
  CONFERE(listaTem("kitsu:9"), "kitsu:9 na lista (series distintas nao colapsam)");
  CONFERE(listaTem("tt7441658"), "tt7441658 na lista (corte do episodio composto)");
  CONFERE(agenda_n() == 3, "tres linhas, nao duas: veio %d", agenda_n());

  // =========================================================================
  // 2. ORDEM DA MONTAGEM SOB PRESSAO DO TETO (T014)
  // =========================================================================
  // AG_MAX = 150. Com 160 salvos, quem enche a lista e o que o dono esta
  // assistindo AGORA — o historico recente vem antes da biblioteca, como no
  // calendarTargets.js do oficial.
  limparProgresso();
  assert(AG_MAX == 150);
  semearSalvos(AG_MAX + 10);
  registrarProgresso("ttASSISTINDO", -1);
  agenda_montar();
  CONFERE(agenda_n() == AG_MAX, "a lista enche no teto: veio %d", agenda_n());
  CONFERE(listaTem("ttASSISTINDO"),
          "serie em progresso recente entra mesmo quando a biblioteca passe do teto");
  CONFERE(listaTem("ttSALVA148"),
          "salvos continuam entrando atras do progresso recente");

  // Historico ANTIGO (ou migrado sem instante) perde para a biblioteca: no
  // oficial as "sementes" so preenchem o que sobrou (calendarTargets.js).
  limparProgresso();
  registrarProgresso("ttVELHO", 200);
  agenda_montar();
  CONFERE(agenda_n() == AG_MAX, "teto de novo: veio %d", agenda_n());
  CONFERE(!listaTem("ttVELHO"), "historico de 200 dias nao disputa com a biblioteca");

  limparProgresso();
  registrarProgresso("ttSEM_DATA", 0);
  registrarProgresso("ttRECENTE", 89);
  registrarProgresso("ttANTIGO", 91);
  agenda_montar();
  CONFERE(listaTem("ttRECENTE"), "89 dias: prioridade");
  CONFERE(!listaTem("ttANTIGO") && !listaTem("ttSEM_DATA"), "91 dias e sem data: depois da biblioteca");
  CONFERE(!listaTem("ttSALVA149"), "somente uma serie recente tomou uma vaga");

  // Sem pressao, nada some: salvos + recente + antigo convivem.
  limparProgresso();
  semearSalvos(2);
  registrarProgresso("ttASSISTINDO", -1);
  registrarProgresso("ttVELHO", 200);
  agenda_montar();
  CONFERE(agenda_n() == 4, "sem pressao a lista tem tudo: veio %d", agenda_n());
  CONFERE(listaTem("ttASSISTINDO") && listaTem("ttVELHO"),
          "recente e antigo entram quando ha lugar");
  CONFERE(listaTem("ttSALVA0") && listaTem("ttSALVA1"), "salvos entram");

  // =========================================================================
  // 3. FONTES DA PASTA (T109): `sources` VAZIO CAI PARA `catalogSources`
  // =========================================================================
  // O payload exportado pelo web (withCatalogSources em collectionsStore.js)
  // carrega as DUAS listas; getCollectionFolderSources so le a legada quando a
  // nova vem vazia. O nativo (lerColecaoWeb) tem de cair do mesmo jeito —
  // js_array devolve NULL para `[]`, e a cadeia cai em catalogSources.
  cat_definir_tudo(NULL, 0, NULL, 0);
  CONFERE(col_definir_json(
    "{\"collections\":[{\"id\":\"c1\",\"title\":\"Legado\",\"folders\":["
    "{\"id\":\"f1\",\"title\":\"Antiga\",\"sources\":[],"
    "\"catalogSources\":[{\"addonBaseUrl\":\"https://addon/abc\",\"type\":\"movie\",\"catalogId\":\"top\"}]}]}]}") == 1);
  {
    const ColFolder *f = col_folder(0);
    CONFERE(f && !strcmp(f->id, "f1"), "a pasta com fonte legada entrou");
    CONFERE(f && f->nSources == 1 && !strcmp(f->sources[0].catId, "top") &&
            !strcmp(f->sources[0].base, "https://addon/abc"),
            "a fonte veio de catalogSources (n=%d)", f ? f->nSources : -1);
  }

  cat_definir_tudo(NULL, 0, NULL, 0);
  limparProgresso();

  if (falhas) { printf("FALHOU: %d\n", falhas); return 1; }
  puts("PASS: meta182 (identidade da agenda, ordem sob pressao, fontes legadas).");
  return 0;
}
