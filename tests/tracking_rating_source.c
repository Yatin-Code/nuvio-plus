// Offline test of the actual tracking settings choice and defaults.
#include "../src/ajustes.c"
#include <assert.h>
#ifndef TEST_REAL_DISK
static char arquivo[64], salvo[100000];
static const char *fixture;
static int fixtureReadError;
#endif
static int perfil_atual = 2;
#ifndef TEST_REAL_DISK
char *dados_ler(const char *nome) { (void)nome; return fixture ? strdup(fixture) : NULL; }
int dados_ler_verificado(const char *nome, char **out) {
  (void)nome; *out = NULL;
  if (fixtureReadError && --fixtureReadError == 0) return -1;
  if (!fixture) return 0;
  *out = strdup(fixture); return *out ? 1 : -1;
}
#endif
int perfis_ativo(void) { return perfil_atual; }
#ifndef TEST_REAL_RULE
int fonteregra_perfil_restaurar(int perfil) { (void)perfil; return 0; }
#endif
#ifndef TEST_REAL_DISK
int dados_gravar(const char *nome, const char *texto) {
  snprintf(arquivo, sizeof arquivo, "%s", nome);
  snprintf(salvo, sizeof salvo, "%s", texto);
  return 1;
}
#endif
#ifndef TEST_REAL_RULE
void fonteregra_perfil_guardar(int perfil) { (void)perfil; }
#endif
// Unrelated settings and UI side effects are inert in this offline fixture.
int iptv_contas(IptvConta *out, int max) { (void)out; (void)max; return 0; }
int fontefalha_provedores(void) { return 0; }
int fontefalha_addons(void) { return 0; }
void fontefalha_filtro(FonteFiltroConfig *out) { memset(out, 0, sizeof *out); }
int fontefalha_provedor_limite(int s) { (void)s; return 0; }
int fontefalha_addon_limite(const char *s) { (void)s; return 0; }
const char *ling_opcao_codigo(int i) { (void)i; return ""; }
void ling_conta_legenda(const char *v) { (void)v; }
void ling_conta_legenda2(const char *v) { (void)v; }
void ling_conta_audio(const char *v) { (void)v; }
void ling_conta_audio2(const char *v) { (void)v; }
void ling_local_audio(const char *v) { (void)v; }
void ling_local_audio2(const char *v) { (void)v; }
void ling_local_legenda(const char *v) { (void)v; }
void ling_local_legenda2(const char *v) { (void)v; }
int selospacote_n(void) { return 0; }
const PosterProvCfg *posterprov_cfg(void) { static PosterProvCfg c; return &c; }
void posterprov_configurar(const PosterProvCfg *c) { (void)c; }
int nf_na_posicao_ord(int pos, int first) { (void)first; return pos; }
#ifndef TEST_REAL_DISK
void dados_marcar_sujo(int leve) { (void)leve; }
#endif
void ajlog_mudou(const char *key, int old, int newv, AjlogOrigem origin, unsigned ms) { (void)key; (void)old; (void)newv; (void)origin; (void)ms; }
void legenda2_atualizar_offset_manual(int ms) { (void)ms; }
void sync_proteger_ajustes_locais(void) {}
Uint32 SDLCALL SDL_GetTicks(void) { return 0; }
static int t, s, m;
int trakt_ativo(void) { return t; }
int simkl_ativo(void) { return s; }
int mdblistauth_ligado(void) { return m; }
int main(void) {
#ifdef TEST_REAL_DISK
  const char *dir = getenv("NUVIO_DADOS"); char *text;
  assert(dir && !strncmp(dir, "/tmp/nuvio-rating-source.", 25));
  dados_iniciar(dir); assert(!strcmp(dados_dir(), dir));
  snprintf(dirAjustes, sizeof dirAjustes, "%s", dir);
  perfil_atual = 1; valor[AJ_RATINGS_FONTE] = 3; valor[AJ_MDB_THRESHOLD] = 7; ajustes_perfil_guardar(1);
  perfil_atual = 2; valor[AJ_RATINGS_FONTE] = 2; valor[AJ_MDB_THRESHOLD] = 20; ajustes_perfil_guardar(2);
  perfil_atual = 1; valor[AJ_RATINGS_FONTE] = 0;
  assert(ajustes_perfil_restaurar(1) && valor[AJ_RATINGS_FONTE] == 3 && ajustes_mdblist_threshold() == 87);
  perfil_atual = 2; assert(ajustes_perfil_restaurar(2) && valor[AJ_RATINGS_FONTE] == 2 && ajustes_mdblist_threshold() == 100);
  perfil_atual = 3; assert(!ajustes_perfil_restaurar(3) && valor[AJ_RATINGS_FONTE] == 0 && ajustes_mdblist_threshold() == 80);
  assert(dados_gravar("ajustes-p3.txt", "trackingRatingsSourceLocal 99\ntrackingMdblistThresholdLocal 99\n"));
  valor[AJ_RATINGS_FONTE] = 3; valor[AJ_MDB_THRESHOLD] = 7;
  assert(ajustes_perfil_restaurar(3) && valor[AJ_RATINGS_FONTE] == 0 && ajustes_mdblist_threshold() == 80);
  assert(dados_gravar("ajustes-p3.txt", "trackingRatingsSourceLocal 0\n"));
  valor[AJ_MDB_THRESHOLD] = 20;
  assert(ajustes_perfil_restaurar(3) && ajustes_mdblist_threshold() == 80);
  text = dados_ler("ajustes-p1.txt"); assert(text && strstr(text, "trackingRatingsSourceLocal 3\n")); free(text);
  puts("PASS tracking rating source real disk profile isolation"); return 0;
#else
  int ids[21]; const char *labels[21];
  assert(dePerfil(AJ_MDB_THRESHOLD));
  assert(valorPadrao[AJ_MDB_THRESHOLD] == 0 && ajustes_mdblist_threshold() == 80);
  valor[AJ_MDB_THRESHOLD] = 20; assert(ajustes_mdblist_threshold() == 100);
  valor[AJ_MDB_THRESHOLD] = 0;

  assert(clone02TrackingOpcoes(TRACK_MDB_THRESHOLD, ids, labels) == 21);
  assert(ids[0] == 0 && ids[20] == 20 && !strcmp(labels[0], "80%") && !strcmp(labels[20], "100%"));
  assert(clone02TrackingRows() == TRACK_ROWS - 1);
  m = 1; assert(clone02TrackingRows() == TRACK_ROWS); m = 0;
  assert(clone02TrackingWindowStart(21, 0) == 0);
  assert(clone02TrackingWindowStart(21, 20) == 13);
  clone02TraktFoco = TRACK_MDB_THRESHOLD; clone02TraktDialog = TRACK_MDB_THRESHOLD;
  assert(clone02TrackingValidarEstado());
  assert(clone02TraktFoco == TRACK_RATINGS && clone02TraktDialog == -1);
  assert(!clone02TrackingValidarEstado());
  assert(valorPadrao[AJ_RATINGS_FONTE] == 0 && dePerfil(AJ_RATINGS_FONTE));
  assert(clone02TrackingOpcoes(TRACK_RATINGS, ids, labels) == 1 && ids[0] == 0);
  t = s = m = 1;
  assert(clone02TrackingOpcoes(TRACK_RATINGS, ids, labels) == 4);
  assert(ids[0] == 0 && ids[1] == 1 && ids[2] == 2 && ids[3] == 3);
  valor[AJ_RATINGS_FONTE] = 3;
  assert(clone02TrackingValorAtual(TRACK_RATINGS) == 3);
  ajustes_perfil_guardar(2);
  assert(!strcmp(arquivo, "ajustes-p2.txt"));
  assert(strstr(salvo, "trackingRatingsSourceLocal 3\n"));

  fixture = "trackingRatingsSourceLocal 3\n";
  valor[AJ_RATINGS_FONTE] = 0;
  assert(ajustes_perfil_restaurar(2));
  assert(valor[AJ_RATINGS_FONTE] == 3);
  fixture = "trackingRatingsSourceLocal 2\n"; perfil_atual = 1;
  assert(ajustes_perfil_restaurar(1));
  assert(valor[AJ_RATINGS_FONTE] == 2);
  fixture = "libraryRowLocal 0\n"; perfil_atual = 3;
  assert(ajustes_perfil_restaurar(3));
  assert(valor[AJ_RATINGS_FONTE] == 0);
  fixture = "trackingRatingsSourceLocal 99\n";
  valor[AJ_RATINGS_FONTE] = 3;
  assert(ajustes_perfil_restaurar(3));
  assert(valor[AJ_RATINGS_FONTE] == 0);
  fixture = NULL; valor[AJ_RATINGS_FONTE] = 3;
  assert(!ajustes_perfil_restaurar(3));
  assert(valor[AJ_RATINGS_FONTE] == 0);
  puts("PASS tracking rating source choices and profile restore");
  return 0;
#endif
}
