// Duples de servicos de plataforma para o teste do menu de Continuar
// Assistindo (tests/cwhome.c). Nenhum deles participa das acoes do menu: sao
// efeitos colaterais do blob de ajustes (recarregar contas, perfis de memoria,
// servidores) e da escala de texto. Mantidos inertes aqui para o binario do
// teste nao arrastar rede, player nem servidores de midia.
void audioesc_soltar(void) {}
void dws_fechar(void *w) { (void)w; }
void emby_carregar(void) {}
void jellyfin_carregar(void) {}
void plex_carregar(void) {}
void stalker_carregar(void) {}
void xtream_carregar(void) {}
void plugins_iniciar(void) {}
void sorg_recarregar(void) {}
void lst_iniciar(void) {}
void ltv_pref_carregar(int perfil) { (void)perfil; }
void ltv_urls_carregar(int perfil) { (void)perfil; }
void sync_proteger_ajustes_locais(void) {}
int perfis_ativo_addons(void) { return 0; }
void player_dir(const char *dir) { (void)dir; }
void *player_leg_estilo(void) { return 0; }
void player_leg_estilo_carregar(void) {}
int player_leg_estilo_definir(const void *estilo, int tocou) {
  (void)estilo; (void)tocou; return 0;
}
int fontefiltro_config_validar(const void *cfg) { (void)cfg; return 1; }
int fontefiltro_grupos_normalizar(const char *csv, char *saida, unsigned n) {
  (void)csv; if (saida && n) saida[0] = 0; return 0;
}
int iptv_contas(void *out, int max) { (void)out; (void)max; return 0; }
void txt_definir_fonte_interface(int familia) { (void)familia; }
void gfx_escala_ui_definir(float s) { (void)s; }
void gfx_escala_txt_definir(float s) { (void)s; }
float tex_aspecto(const char *caminho) { (void)caminho; return 0.0f; }
// O menu do CATALOGO (ctxmenu.c) tem o proprio teste em tests/ctxhome.sh; aqui
// ele e um contador para provar que a fileira comum continua indo para la.
int ctx_abrir_cartaz_home_chamadas;
void ctx_abrir_cartaz_home(int indice) { (void)indice; ctx_abrir_cartaz_home_chamadas++; }
// Orcamento de memoria de imagem/EPG: o ajuste apenas informa o numero; sem
// textura nem grade neste binario, as tres ficam inertes.
void tex_orcamento_info(int *mb, long *memTotal, int *fixo, int *slots) {
  if (mb) *mb = 0;
  if (memTotal) *memTotal = 0;
  if (fixo) *fixo = 0;
  if (slots) *slots = 0;
}
void epg_memoria_definir(int modo, long ramMB) { (void)modo; (void)ramMB; }
void tex_definir_orcamento_mb(int mb) { (void)mb; }
