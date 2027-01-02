// CAST DO APP_EXTRAS NA FICHA (descoberta.c desc_meta_elenco) — T224,
// detailAppExtrasCast.test.mjs do js de referencia. Sem rede e sem janela.
// O que o aparelho precisa mostrar:
//   1. app_extras.cast (AIOMetadata/Nuvio) vira a fileira de elenco, com
//      nome, papel, foto e o id da PESSOA no TMDB (tmdbId);
//   2. camelCase appExtras tambem e lido (o mapa do site aceita os dois);
//   3. entrada sem nome (ou so com espacos) nao entra na fileira; papel
//      null fica vazio;
//   4. cast na raiz (strings do Stremio/Cinemeta) continua funcionando, e
#include <assert.h>
#include <unistd.h>
int ajustes_social(void) { return 1; }
int ajustes_hist_conta(void) { return 1; }
int ajustes_busca_cinemeta(void) { return 1; }
int ajustes_busca_nuvio(void) { return 0; }   // #311: Primeiro (padrao)
int ajustes_ocultar_nao_lancados(void) { return 0; }   // #369: descoberta.c le o ajuste
int ajustes_ocultar_filmes_vistos(void) { return 0; }    // #366: descoberta.c le o ajuste
#include "../src/descoberta.c"
unsigned cat_revisao_itens(void) { return 0; }
// This fixture has no watched-provider progress or episode-art backend.
int trakt_cw_concluiu(const char *id, long long ms) { (void)id; (void)ms; return 0; }
int trakt_e_a_seguir(const char *id) { (void)id; return 0; }
int prog_oculto_soltar(const char *id, long long ms) { (void)id; (void)ms; return 0; }
int prog_oculto_vence(const char *id, long long ms) { (void)id; (void)ms; return 0; }
int cat_indice_vivo(int i, const char *id) { (void)i; (void)id; return -1; }
int arte_reserva_episodios(const char *id, const char *body) { (void)id; (void)body; return 0; }
int ajustes_nota_episodio(int fonte) { (void)fonte; return 0; }
int cat_visto(const CatItem *item) { (void)item; return 0; }
int cat_copiar_por_id(const char *id, const char *tipo, CatItem *item) {
  (void)id; (void)tipo; (void)item; return 0;
}
// Dispositivo com GPU normal: o cache de colecoes fica ativo (stubs, drift G04).
int gpun_restrito(void) { return 0; }
#include "jellyfin_stub.inc"
Uint32 SDL_GetTicks(void) { return 0; }
unsigned recomenda_geracao(void) { return 1; }

// ------------------------------------------------------------------ o addon
#define BASE "https://xperience.example/abc"
#define AID  "app.xperience.demo"

static int sondaLeu;          // addons_manifesto_lido ja passou?
static int limiteFileiras = 16;
static int addonAtivo = 1;

// Seis catalogos: quatro dentro da colecao, dois soltos. A ordem coloca os da
// colecao PRIMEIRO de proposito — e assim que o Xperience declara os dele, e e
// o que faz o teto ser gasto pelos errados.
static const char *MANIFESTO =
  "{\"id\":\"" AID "\",\"name\":\"Xperience\",\"resources\":[\"catalog\"],\"catalogs\":["
  "{\"type\":\"movie\",\"id\":\"col_a\",\"name\":\"Col A\"},"
  "{\"type\":\"movie\",\"id\":\"col_b\",\"name\":\"Col B\"},"
  "{\"type\":\"series\",\"id\":\"col_c\",\"name\":\"Col C\"},"
  "{\"type\":\"movie\",\"id\":\"col_d\",\"name\":\"Col D\"},"
  "{\"type\":\"movie\",\"id\":\"solto_a\",\"name\":\"Solto A\"},"
  "{\"type\":\"movie\",\"id\":\"solto_b\",\"name\":\"Solto B\"}]}";

// A colecao da conta, no shape do collectionsStore.js do web: `addonId` e
// nenhuma `addonBaseUrl`. E isto que o app web do Xperience empurra.
static const char *COLECAO_DA_CONTA =
  "{\"collections\":[{\"id\":\"c9\",\"title\":\"Minha selecao\",\"folders\":["
  "{\"id\":\"f1\",\"title\":\"Pasta 1\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"" AID "\",\"type\":\"movie\",\"catalogId\":\"col_a\"},"
  "{\"provider\":\"addon\",\"addonId\":\"" AID "\",\"type\":\"movie\",\"catalogId\":\"col_b\"}]},"
  "{\"id\":\"f2\",\"title\":\"Pasta 2\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"" AID "\",\"type\":\"series\",\"catalogId\":\"col_c\"},"
  "{\"provider\":\"addon\",\"addonId\":\"" AID "\",\"type\":\"movie\",\"catalogId\":\"col_d\"}]}"
  "]}]}";

int   addons_n(void)              { return addonAtivo; }
const char *addons_base(int i)    { (void)i; return BASE; }
const char *addons_id_manifesto(int i) { (void)i; return ""; }
const char *addons_nome(int i)              { (void)i; return "addon"; }
unsigned addons_versao(void)        { return 1; }   // estatico no teste: sem troca de lista
const char *addons_base_por_id(const char *id) {
  if (!sondaLeu) return "";       // exatamente o que addons.c faz antes da sonda
  return id && !strcmp(id, AID) ? BASE : "";
}
void addons_manifesto_lido(int i, const char *corpo) { (void)i; (void)corpo; sondaLeu = 1; }
void addons_lista_travar(void) {}
void addons_lista_destravar(void) {}
void addons_catalogo_chave(const char *id, const char *base, const char *type, const char *catalog, char *dst, unsigned size) {
  (void)base; snprintf(dst, size, "%s_%s_%s", id, type, catalog);
}
int addons_identidade_recebida(const char *base, unsigned version, uint64_t session, const char *body) {
  (void)base; (void)version; (void)session; addons_manifesto_lido(0, body); return 1;
}
int addons_manifesto_recebido(const char *base, unsigned version, uint64_t session, const char *body) {
  return addons_identidade_recebida(base, version, session, body);
}

// ------------------------------------------------------------------ a rede
char *rede_baixar_st(const char *url, int timeout, const char *const *headers, int *status) {
  (void)headers;
  char *body = rede_baixar(url, timeout);
  *status = body ? 200 : 0;
  return body;
}
static int pedidosDeCatalogo;
static int snapshotValido, snapshotTem;
static int preservarFixture;
static CatFileira antigaFixture;
char *rede_baixar(const char *url, int t) {
  (void)t;
  if (strstr(url, "/manifest.json")) return strdup(MANIFESTO);
  if (strstr(url, "/catalog/")) {
    pedidosDeCatalogo++;
    return strdup("{\"metas\":[{\"id\":\"tt1\",\"name\":\"Um\",\"poster\":\"1.jpg\"},"
                  "{\"id\":\"tt2\",\"name\":\"Dois\",\"poster\":\"2.jpg\"}]}");
  }
  return NULL;
}

// ------------------------------------------------------- o que a home recebe
static CatFileira publicadas[CAT_FIL_MAX];
static int nPublicadas;
static void guardar(const CatFileira *f, int n) {
  if (n > CAT_FIL_MAX) n = CAT_FIL_MAX;
  memcpy(publicadas, f, sizeof(CatFileira) * (size_t)n);
  nPublicadas = n;
}
void cat_definir_tudo(const CatItem *l, int q, const CatFileira *f, int n) {
  (void)l; (void)q; guardar(f, n);
}
void cat_republicar_fileiras(const CatFileira *f, int n) { guardar(f, n); }

// ------------------------------------------------------------------ o resto
void  SDL_Delay(Uint32 ms)                 { usleep(ms * 1000); }
int   ajustes_cw_fonte(void)               { return 0; }
int   ajustes_cw_ordem(void)               { return 0; }   // Padrao (issue #127)
int ajustes_cw_janela_dias(void) { return 0; } // No watched-history window in this fixture.
int ajustes_cw_concluido(void)             { return 90; }   // padrao (issue #326)
int ajustes_cw_minimo(void)                { return 1; }    // padrao (issue #326)
int   ajustes_itens_fileira(void)          { return 12; }   // padrao (#163)
int   ajustes_cw_mostrar_nao_exibidos(void) { return 1; }
int   ajustes_cw_proximo(void) { return 1; }
int   ajustes_idioma_ingles(void)          { return 0; }
int ajustes_idioma(void) { return 0; }
unsigned homeestado_geracao(void) { return 1; }
int homeestado_contexto_valido(void) { return snapshotValido; }
int homeestado_tem_fileira(const char *chave) { return snapshotTem && chave && !strcmp(chave, "old-row"); }
int homeestado_ordem_fileira(const char *chave) { (void)chave; return -1; }
void homeestado_salvar(const CatFileira *f, int n) { (void)f; (void)n; }
int homeestado_salvar_se_geracao(const CatFileira *f, int n, unsigned g) { (void)f; (void)n; return g == 1; }
int homeestado_identidade_geracao(unsigned g, char *d, unsigned z, int *p) {
  if (g != 1) return 0;
  if (d && z) snprintf(d, z, ""); if (p) *p = 1; return 1;
}
const char *sessao_usuario(void) { return ""; }
// Contexto em partes (homeestado.h, 1.4.5): constante aqui, entao nada muda
// no meio da montagem e o fim dela segue o caminho de sempre.
void homeestado_contexto(HomeContexto *c) { *c = (HomeContexto){0}; c->perfil = 1; }
int homeestado_mudancas(const HomeContexto *a, const HomeContexto *b) { (void)a; (void)b; return 0; }
const char *homeestado_mudancas_texto(int m, char *b, unsigned t) { (void)m; if (b && t) b[0] = 0; return b; }
const CatFileira *cat_fileira(int i) { return preservarFixture && i == 0 ? &antigaFixture : NULL; }
int cat_n_fileiras(void) { return preservarFixture; }
int cat_copiar_fileira(const char *k, CatItem *o, int m, CatFileira *meta) {
  (void)meta;
  if (preservarFixture && m > 0 && !strcmp(k, antigaFixture.chave)) {
    memset(o, 0, sizeof *o); snprintf(o->imdb, sizeof o->imdb, "tt_preserved");
    return 1;
  }
  return 0;
}
int cat_gravar_cache_se_identidade(const char *d, const char *u, int p) {
  (void)d; (void)u; (void)p; return 1;
}
// Integracao TMDB ligada por padrao, como no app de verdade — o portao
// desc_chave_tmdb consulta estes stubs pelo caminho inteiro.
int   ajustes_tmdb_ligado(void)            { return 1; }
int ajustes_tmdb_elenco(void) { return 0; }
int ajustes_fonte_biblioteca(void) { return 0; }
char *dados_caminho(char *dst, unsigned size, const char *name) {
  (void)dst; (void)size; (void)name; return NULL;
}
int cat_indice_por_imdb_tipo(const char *id, const char *type) { (void)id; (void)type; return -1; }
int cat_gravar_cache_se_sessao(const char *dir, const char *user, int profile, uint64_t session) {
  (void)session; return cat_gravar_cache_se_identidade(dir, user, profile);
}
int   ajustes_meta_externo(void)           { return 0; }
int   ajustes_meta_so_cinemeta(void)        { return 0; }
int   addons_aceita_id(int i, const char *t, const char *id) { (void)i; (void)t; (void)id; return -1; }
const char *ajustes_tmdb_idioma(void)      { return "pt-BR"; }
int   cat_acrescentar(const CatItem *i)    { (void)i; return -1; }
void  cat_atualizar_item(int i, const CatItem *n) { (void)i; (void)n; }
void  cat_atualizar_item_sem_abas(int i, const CatItem *n) { (void)i; (void)n; }
// 2.0.3: fios da descoberta copiam e escrevem por partes (2b4234eb, 70acffaf).
int   cat_copiar_item(int i, CatItem *s) { (void)i; (void)s; return 0; }
int   cat_completar_sinopse(int i, const char *im, const char *si, const char *ti) { (void)i; (void)im; (void)si; (void)ti; return 0; }
int cat_completar_basico(int i, const CatItem *c) { (void)i; (void)c; return 0; }
int   cat_aplicar_localizado(int i, const char *im, const char *ti, const char *si, const char *lo, const char *fu) { (void)i; (void)im; (void)ti; (void)si; (void)lo; (void)fu; return 0; }
int   ajustes_tmdb_basico(void)            { return 0; }
int   ajustes_fundo_addon(void)              { return 0; }
int   ajustes_logo_addon(void)               { return 0; }
int   ajustes_tmdb_arte(void)              { return 0; }
void  cat_cache_substituido(void)          { }
void  cat_definir_episodios(int i, const CatEp *l, int n) { (void)i; (void)l; (void)n; }
int   cat_do_cache(void)                   { return 0; }
int   cat_n(void)                          { return 0; }
int   cat_home_apenas_fixas(void)          { return 0; }   // not a progressive publish here
int   cat_mesclar_listas(const CatItem *v, int q) { (void)v; (void)q; return 0; }   // no watchlist/collection rows in this fixture
unsigned long cat_assinatura(void)         { return 0; }
unsigned long cat_assinatura_de(const CatItem *l, int q, const CatFileira *f, int n) {
  (void)l; (void)q; (void)f; (void)n; return 1; }
int   cat_gravar_cache(const char *d)      { (void)d; return 0; }
int   cat_indice_por_imdb(const char *s)   { (void)s; return -1; }
const CatItem *cat_item(int i)             { (void)i; return NULL; }
int   cat_n_episodios(int i)               { (void)i; return 0; }
double cat_relogio_ms(void)                { return 0.0; }   // descoberta.c times publicarMontagem; the value is only logged
void  fil_gravar_registro(void)            { }
int   fil_lista_e_deste_perfil(int p)       { (void)p; return 1; }
unsigned fil_perfil_geracao(void)          { return 0; }
FilPassada fil_passada_ler(void)          { FilPassada p = {0, 0}; return p; }
int   fil_passada_valida(const FilPassada *p) { (void)p; return 1; }
void  fil_registrar_de(const FilPassada *p, const char *c, const char *t, const char *a, const char *k, int n) { (void)p; (void)c; (void)t; (void)a; (void)k; (void)n; }
void  fil_registrar_se_couber_de(const FilPassada *p, const char *c, const char *t, const char *a, const char *k) { (void)p; (void)c; (void)t; (void)a; (void)k; }
int   fil_podar_catalogos(const char *const *ids, const char *const *bases, int n,
                          int perfilDaLista) {
  (void)ids; (void)bases; (void)n; (void)perfilDaLista; return 0; }
int fil_marcar_declaradas(const char *const *chaves, int n, int perfilDaLista) { (void)chaves; (void)n; (void)perfilDaLista; return 0; }
int fil_marcar_sem_addon(const char *const *ids, const char *const *bases, const int *ativos, int n, int perfilDaLista) {
  (void)ids; (void)bases; (void)ativos; (void)n; (void)perfilDaLista; return 0;
}
int   fil_addon_novo(const char *id, const char *base) { (void)id; (void)base; return 0; }
int   addons_perfil_da_lista(void)         { return 0; }
int addons_base_desligada(const char *b) { (void)b; return 0; }   // 203-desligados
int   addons_ativo(int i)                  { (void)i; return 1; }
int   addons_fornece(int i, int oque)     { (void)i; (void)oque; return 0; }
int   addons_sondado(int i)              { (void)i; return 0; }
int   fil_limite(void)                     { return limiteFileiras; }
int   fil_oculta(const char *c)            { (void)c; return 0; }
int   fil_adicionada_na_tv(const char *c) { (void)c; return 0; }
int   fil_estado_chave(const char *c) { (void)c; return -1; }
const char *fil_hero_fonte(void) { return ""; }
// A assinatura ganhou addon/tipo/contagem quando a folha de fileiras passou a
// dizer de onde cada fileira vem. Este teste nao tem opiniao sobre nada disso.
// Dubles da escolha da cota (#126): nada escolhido na TV, e o registro dos
// catalogos fora da cota nao interessa a este teste.
int fil_escolhida(const char *c) { (void)c; return -1; }
int fil_migrar_197(const char *const *c, int n) { (void)c; (void)n; return 0; }
void fil_registrar_se_couber(const char *c, const char *t, const char *a,
                             const char *tp) { (void)c; (void)t; (void)a; (void)tp; }
void  fil_registrar(const char *c, const char *t, const char *a,
                    const char *tp, int itens) {
  (void)c; (void)t; (void)a; (void)tp; (void)itens;
}
int   fil_tem_ordem(void)                  { return 0; }
int   fil_unir(const char *const *c, int n, int *s, int m) {
  int i; (void)c; for (i = 0; i < n && i < m; i++) s[i] = i; return i;
}
const char *i18n(const char *s)            { return s; }
const char *idioma_mes_data(int mes, const char *nomePt) { (void)mes; return nomePt; }
void  marco(const char *n)                 { (void)n; }
void  prog_chave(char *d, unsigned n, const char *c, int t, int e) {
  (void)c; (void)t; (void)e; if (n) d[0] = 0;
}
void  prog_content_id(char *d, unsigned n, const char *i, int *t, int *e) {
  (void)i; (void)t; (void)e; if (n) d[0] = 0;
}
int   prog_ler(ProgRegistro *s, int m)     { (void)s; (void)m; return 0; }
int   prog_por_chave(const char *c, ProgRegistro *s) { (void)c; (void)s; return 0; }
// "Tirar de Continuar assistindo" (desc_tirar_continuar, tests/cwremover.sh).
void  prog_remover(const char *c)          { (void)c; }
void  prog_marcar_removido(const char *i)  { (void)i; }
int   prog_removido_vence(const char *i, long long ms) { (void)i; (void)ms; return 0; }
int   cat_tirar_continuar(const char *i)   { (void)i; return 0; }
int   trakt_continuar(CatItem *s, int m)   { (void)s; (void)m; return 0; }
int   trakt_continuar_falhou(void)        { return 0; }
int   perfis_ativo(void)                  { return 1; }
// Simkl (issue #110): sem vinculo nos testes de fileira, como o Trakt acima.
int   simkl_ativo(void)                    { return 0; }

// "A seguir" da conta (#199): so para linkar; sem vistos, nada semeia.
int   trakt_ativo(void)                    { return 1; }
int   ajustes_cw_do_episodio_mais_alto(void) { return 1; }
int   contalib_sementes_a_seguir(ContaSemente *s, int m, int a) { (void)s; (void)m; (void)a; return 0; }
int   simkl_continuar(CatItem *s, int m)   { (void)s; (void)m; return 0; }
int   simkl_e_a_seguir(const char *id)     { (void)id; return 0; }
int   simkl_plantowatch(CatItem *s, int m) { (void)s; (void)m; return 0; }
int   ajustes_salvos_no_simkl(void)        { return 0; }
int   trakt_enfeitar_lote(CatItem *s, int n) { (void)s; (void)n; return 0; }
int   trakt_lista(const char *q, CatItem *s, int m) { (void)q; (void)s; (void)m; return 0; }
int   trakt_lista_cresc(const char *q, CatItem **s, int m) { (void)q; (void)s; (void)m; return 0; }
// O servico social proprio (recomenda.c) fica fora deste teste: a uniao e so o que o Trakt trouxe.
int   recomenda_social_mesclar(CatItem *i, int nTrakt, int max) { (void)i; (void)max; return nTrakt; }
int   trakt_social(CatItem *s, int m)      { (void)s; (void)m; return 0; }
// Fontes nao-addon (issue #44) e a refazagem da fileira CW (#38): o cenario
// testado nao tem nenhum dos dois, mas o codigo referencia os simbolos.
void  cat_trocar_continuar(const CatItem *l, int q) { (void)l; (void)q; }
const char *nuvem_trakt_cliente(void)      { return ""; }
char *rede_baixar_com(const char *u, int t, const char *const *c) {
  (void)c; return rede_baixar(u, t); }

static void limpar(CatItem *d) { memset(d, 0, sizeof *d); }

int main(void) {
  CatItem d;

  // 1. app_extras.cast com objetos completos (Parasite, o caso do js).
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"id\":\"tt6751668\",\"type\":\"movie\",\"name\":\"Parasite\","
    "\"director\":[\"Bong Joon Ho\"],"
    "\"app_extras\":{\"cast\":["
    "{\"name\":\"Song Kang-ho\",\"character\":\"Kim Ki-taek\","
    "\"photo\":\"https://image.tmdb.org/t/p/w276/kBM9.jpg\",\"tmdbId\":20738},"
    "{\"name\":\"Lee Sun-kyun\",\"character\":\"Park Dong-ik\",\"photo\":\"\",\"tmdbId\":115290}"
    "]}}", &d, 0) == 2);
  assert(!strcmp(d.elenco[0].nome, "Song Kang-ho") &&
         !strcmp(d.elenco[0].papel, "Kim Ki-taek"));
  assert(!strcmp(d.elenco[0].foto, "https://image.tmdb.org/t/p/w276/kBM9.jpg"));
  assert(d.elenco[0].tmdb == 20738);
  assert(!strcmp(d.elenco[1].nome, "Lee Sun-kyun") && d.elenco[1].tmdb == 115290);
  assert(!strcmp(d.direcao, "Bong Joon Ho"));   // o credito do hero continua

  // 2. camelCase appExtras: mesma coisa.
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"id\":\"tt1\",\"type\":\"movie\",\"name\":\"Test\","
    "\"appExtras\":{\"cast\":["
    "{\"name\":\"Ana\",\"character\":null,\"tmdbId\":42}]}}", &d, 0) == 1);
  assert(!strcmp(d.elenco[0].nome, "Ana") && !d.elenco[0].papel[0]);
  assert(d.elenco[0].tmdb == 42);

  // 3. Nome vazio ou so espacos NAO entra; nome com espacos nas bordas e aparado.
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"id\":\"tt1\",\"type\":\"movie\",\"name\":\"Test\","
    "\"appExtras\":{\"cast\":["
    "{\"name\":\" \",\"character\":\"Cameo\"},"
    "{\"name\":\"Ana\",\"character\":null},"
    "{\"name\":\"  Bia  \",\"character\":\"Bia P\"}]}}", &d, 0) == 2);
  assert(!strcmp(d.elenco[0].nome, "Ana"));
  assert(!strcmp(d.elenco[1].nome, "Bia") && !strcmp(d.elenco[1].papel, "Bia P"));

  // 4. Cast na raiz (strings do Stremio) sem app_extras; sem cast fica vazia.
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"id\":\"tt2\",\"type\":\"movie\",\"name\":\"Test\","
    "\"cast\":[\"Cho Yeo-jeong\",\"Park So-dam\"]}", &d, 0) == 2);
  assert(!strcmp(d.elenco[0].nome, "Cho Yeo-jeong"));
  assert(!strcmp(d.elenco[1].nome, "Park So-dam"));
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"id\":\"tt0000001\",\"type\":\"movie\",\"name\":\"Unknown\"}", &d, 0) == 0);
  assert(d.nElenco == 0);

  // 5. soVazios: quem ja estava recebe o tmdbId que faltava; o conhecido
  //    nao e trocado por outro provedor.
  limpar(&d);
  assert(desc_meta_elenco(
    "{\"cast\":[{\"name\":\"Antigo\"}]}", &d, 0) == 1);
  d.elenco[0].tmdb = 777;
  assert(desc_meta_elenco(
    "{\"app_extras\":{\"cast\":["
    "{\"name\":\"Antigo\",\"tmdbId\":999},"
    "{\"name\":\"Novo\",\"tmdbId\":55}]}}", &d, 1) == 2);
  assert(d.elenco[0].tmdb == 777);   // id conhecido fica
  assert(d.elenco[1].tmdb == 55);    // lacuna da pessoa nova e preenchida

  puts("cast do app_extras: snake/camel, tmdbId da pessoa, nome vazio e raiz PASS");
  return 0;
}
