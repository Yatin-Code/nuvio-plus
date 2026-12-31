// Test-only inert dependencies for offline public settings import.
void arte_fonte_chave_fanart(const char *s) { (void)s; }
void artehero_fanart_disponivel(int v) { (void)v; }
void audiomem_definir_perfil(int v) { (void)v; }
int curadoria_definir_url(const char *s) { (void)s; return 1; }
void debrid_conta_iniciar(DebridConta *c) { memset(c, 0, sizeof *c); }
void debrid_conta_definir(DebridConta *c, const char *s, const char *k) { (void)c; (void)s; (void)k; }
void debrid_aplicar_chaves_locais(const DebridConta *c) { (void)c; }
void discord_recarregar(void) {}
void emby_carregar(void) {}
int experiencia_conta_aplicar(int a, int b, int c, int d, int e, int f, int g, int h) { (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h; return 0; }
void fil_recarregar(void) {}
int fontefalha_arquivo(const char *s) { (void)s; return 1; }
void fontefalha_config_ler(void) {}
void fontepref_definir_perfil(int v) { (void)v; }
void fonteregra_carregar(void) {}
int fonteregra_do_blob(const char *s) { (void)s; return 0; }
void gfx_escala_txt_definir(float v) { (void)v; }
void gfx_escala_ui_definir(float v) { (void)v; }
void jellyfin_carregar(void) {}
void legmem_definir_perfil(int v) { (void)v; }
const char *ling_audio(void) { return ""; }
const char *ling_audio2(void) { return ""; }
const char *ling_legenda(void) { return ""; }
const char *ling_conta_audio_valor(void) { return ""; }
const char *ling_conta_audio2_valor(void) { return ""; }
const char *ling_conta_legenda_valor(void) { return ""; }
const char *ling_conta_legenda2_valor(void) { return ""; }
void lst_iniciar(void) {}
void ltv_pref_carregar(int v) { (void)v; }
void ltv_urls_carregar(int v) { (void)v; }
static int testRatingEnabled = -1;
void mdblistciclo_notas(int v) { testRatingEnabled = v; }
int p2p_normalizar_url(const char *s, char *out, unsigned n) { (void)s; if (n) *out = 0; return 1; }
void player_dir(const char *s) { (void)s; }
int player_leg_estilo_definir(const VideoLegendaEstilo *s, int n) { (void)s; (void)n; return 0; }
void plex_carregar(void) {}
void plugins_iniciar(void) {}
int posterprov_extra_normalizar(const char *s, char *out, size_t n) { (void)s; if (n) *out = 0; return 1; }
int posterprov_extrair_token(const char *s, char *out, size_t n, char *inst, size_t ni) { (void)s; if (n) *out = 0; if (ni) *inst = 0; return 1; }
int posterprov_modelo_valido(const char *s) { (void)s; return 1; }
int posterprov_normalizar_instancia(const char *s, char *out, size_t n) { (void)s; if (n) *out = 0; return 1; }
void seekr_chave_propria(int v) { (void)v; }
void seekr_definir_chave(const char *s) { (void)s; }
void selospacote_conta_do_blob(const char *s) { (void)s; }
void selospacote_recarregar(void) {}
void sorg_recarregar(void) {}
void stalker_carregar(void) {}
void txt_definir_fonte_interface(TxtFamilia f) { (void)f; }
void xtream_carregar(void) {}
