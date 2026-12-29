/* Minimal, controllable link stubs for homeestado.c in offline catalog43 tests. */
#include "ajustes.h"
#include "sessao.h"
#include "perfis.h"
#include "fileiras.h"
#include "colecoes.h"
#include "catordem.h"
#include "addons.h"
#include <string.h>

static const char *owner43 = "owner-A";
static int profile43 = 1, config43 = 1;
static const char *ordem43[16];
static int nOrdem43;
static int oculta43;
static const char *addons43[8];
static int nAddons43;
static char addonAtivo43[8];

void cat43_set_owner(const char *o) { owner43 = o ? o : ""; }
void cat43_set_profile(int p) { profile43 = p; }
void cat43_set_config(int c) { config43 = c; }
void cat43_set_addons(const char *const *bases, int n) {
  int i;
  nAddons43 = n > 8 ? 8 : (n > 0 ? n : 0);
  for (i = 0; i < nAddons43; i++) { addons43[i] = bases[i]; addonAtivo43[i] = 1; }
}
void cat43_set_ordem_conta(const char *const *chaves, int n, int oculta) {
  int i;
  nOrdem43 = n > 16 ? 16 : (n > 0 ? n : 0);
  for (i = 0; i < nOrdem43; i++) ordem43[i] = chaves[i];
  oculta43 = oculta;
}

const char *sessao_usuario(void) { return owner43; }
int perfis_ativo(void) { return profile43; }
int ajustes_idioma_ingles(void) { return 0; }
int ajustes_idioma(void) { return 0; }
int ajustes_cw_ligado(void) { return 1; }
int ajustes_cw_estilo(void) { return 0; }
int ajustes_posteres_deitados(void) { return 0; }
float ajustes_espaco_fileiras(void) { return 1.0f; }
float ajustes_espaco_titulos(void)  { return 1.0f; }
int ajustes_rotulos_poster(void) { return 1; }
int ajustes_rotulos_poster_moderno(void) { return 1; }
int ajustes_rotulos_poster_layout(int moderna) { return moderna ? 1 : 1; }
int ajustes_hero_fonte(void) { return config43; }
const char *fil_hero_fonte(void) { return "auto"; }
int fil_limite(void) { return 20; }
int fil_n(void) { return 0; }
const char *fil_chave(int i) { (void)i; return ""; }
int fil_linha_oculta(int i) { (void)i; return 0; }
int fil_linha_tipo(int i) { (void)i; return 0; }
int fil_linha_tam(int i) { (void)i; return 0; }
int catordem_oculta(const char *k, const char *t) {
  (void)k; (void)t; return oculta43;
}
int catordem_tem_ordem(void) { return nOrdem43 > 0 || oculta43; }
int catordem_n(void) { return nOrdem43; }
const char *catordem_chave(int i) { return i >= 0 && i < nOrdem43 ? ordem43[i] : ""; }
int catordem_tem_ocultar_nao_lancados(void) { return 0; }
int catordem_ocultar_nao_lancados(void) { return 0; }
int catordem_tem_ocultar_sublinhado(void) { return 0; }
int catordem_ocultar_sublinhado(void) { return 0; }
int col_n(void) { return 0; }
const ColFolder *col_folder(int i) { (void)i; return NULL; }
unsigned col_hash_estrutura(void) { return 0; }
int addons_n(void) { return nAddons43; }
int addons_base_desligada(const char *b) { (void)b; return 0; }
const char *addons_base(int i) { return i >= 0 && i < nAddons43 ? addons43[i] : ""; }
int addons_tem_catalogo(int i) { (void)i; return 1; }
int addons_ativo(int i) { return i >= 0 && i < nAddons43 ? addonAtivo43[i] : 1; }
int fil_tem_ordem(void) { return 0; }
