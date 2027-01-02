// Regression: missing portable keys and a push before first cloud apply lose settings.
#include "../src/ajustes.c"
#include "nvtmp.h"
#include <assert.h>
#include <unistd.h>
#include <sys/wait.h>

#define main conta_ajustes_main
#include "conta_ajustes.c"
#undef main

static char *cloud;
static int pushes, failPull, editDuringPull;
int nuvem_configurar(const char *d) { (void)d; return 1; }
int nuvem_pronta(void) { return 1; }
const char *nuvem_url(void) { return "https://account.invalid"; }
const char *nuvem_anon(void) { return "test"; }
const char *nuvem_base_login(void) { return ""; }
const char *nuvem_trakt_cliente(void) { return ""; }
const char *nuvem_trakt_segredo(void) { return ""; }
const char *nuvem_simkl_cliente(void) { return ""; }
const char *nuvem_simkl_app(void) { return ""; }
const char *nuvem_ultimo_erro(void) { return ""; }
int nuvem_freio_ativo(void) { return 0; }
void nuvem_falhou(void) {}
void nuvem_ok(void) {}
int nuvem_erro_ausente(const char *s) { (void)s; return 0; }
void nuvem_url_escapar(const char *v, char *d, unsigned n) { snprintf(d, n, "%s", v); }
char *nuvem_post(const char *p, const char *c, const char *b, int *st) {
  (void)p; (void)c; (void)b; *st = 200; return strdup("{}");
}
char *nuvem_tabela(const char *t, const char *q, const char *b, int *st) {
  (void)t; (void)q; (void)b; *st = 200; return strdup("[]");
}
char *nuvem_addon_alternar(const char *q, int a, const char *b, unsigned p, int *st) {
  (void)q; (void)a; (void)b; (void)p; *st = 200; return strdup("[]");
}
const char *nuvem_mdblist_cliente(void) { return "cliente-teste"; }  // o duble do nuvem.c
char *nuvem_rpc_com(const char *f, const char *c, const char *b, int *st) {
  (void)b; *st = 200;
  if (!strcmp(f, "sync_pull_profiles"))
    return strdup("[{\"profile_index\":1,\"name\":\"Test\"}]");
  if (!strcmp(f, "sync_pull_profile_settings_blob")) {
    if (failPull) { *st = 503; return strdup("unavailable"); }
    if (editDuringPull) sync_proteger_ajustes_locais();
    if (!cloud) return strdup("[]");
    char *r = malloc(strlen(cloud) + 32); assert(r);
    sprintf(r, "[{\"settings_json\":%s}]", cloud); return r;
  }
  if (!strcmp(f, "sync_push_profile_settings_blob")) {
    const char *p = strstr(c, "\"p_settings_json\":"); assert(p);
    p = strchr(p, ':') + 1;
    const char *e = js_fim(p); assert(e);
    free(cloud); cloud = strndup(p, (size_t)(e - p)); pushes++;
    return strdup("null");
  }
  return strdup("[]");
}
static void login(void) {
  // Payload: {"sub":"settings-test","exp":4102444800}; no network/auth service.
  dados_gravar("sessao.txt", "eyJhbGciOiJIUzI1NiJ9.eyJzdWIiOiJzZXR0aW5ncy10ZXN0IiwiZXhwIjo0MTAyNDQ0ODAwfQ.test\nrefresh\n0\n");
  sessao_iniciar(); assert(sessao_logada());
  sync_reaplicar_ajustes();
}
static void cycle(void) {
  sync_iniciar();
  for (int i = 0; i < 5000 && sync_estado() == SYNC_RODANDO; i++) usleep(1000);
  assert(sync_estado() == SYNC_PRONTO);
  sync_passo(SDL_GetTicks());
}
static void check(int ok, const char *name) {
  if (!ok) { fprintf(stderr, "FAIL: %s\n", name); exit(1); }
}
#include "ajustes_nuvem.c"
#ifndef SYNCJANK_TEST
int main(int argc, char **argv) {
  assert(argc == 3);
  if (!strcmp(argv[2], "device")) return recovery(argv[0], argv[1]);
  if (!strncmp(argv[2], "device-", 7)) return recoveryStage(argv[1], argv[2]);
  setenv("NUVIO_DADOS", argv[1], 1);
  dados_iniciar(NULL); player_dir(argv[1]);
  if (!strcmp(argv[2], "legacy")) {
    dados_gravar("aparencia-20.txt", "1\n");
    return conta_ajustes_main();
  }
  ajustes_dir(argv[1]); fil_definir_perfil(1);
  if (!strcmp(argv[2], "quota-restart")) {
    check(fil_limite_gravado() == FIL_LIMITE_PADRAO, "cloud device row quota survives process restart");
    return 0;
  }
  login();
  int webEdit = !strcmp(argv[2], "webedit"), quota = !strcmp(argv[2], "quota");
  if (!strcmp(argv[2], "roundtrip") || !strcmp(argv[2], "empty") || webEdit || quota) {
    if (strcmp(argv[2], "empty")) cloud = strdup("{\"version\":1,\"selected_theme\":\"WHITE\",\"features\":{\"layout_settings\":{\"hero_section_enabled\":{\"type\":\"boolean\",\"value\":true}},\"future\":{\"untouched\":42}}}");
    cycle();
    valor[AJ_TEMA] = webEdit ? 1 : AJ_TEMA_DINAMICA;
    valor[AJ_HOME_LAYOUT] = 2; valor[AJ_IDIOMA] = 4;
    valor[AJ_HERO] = 1; valor[AJ_PULAR_ABERTURA] = 0;
    valor[AJ_LEG_LINGUA] = 3; valor[AJ_LEG2_COR] = 2;
    valor[AJ_FONTE_UI] = 1; valor[AJ_RESOLUCAO] = RES_4K;
    dados_gravar("debrid.txt", "realdebrid=SECRET-DEBRID\n");
    dados_gravar("fanart.txt", "SECRET-FANART");
    dados_gravar("posteres.txt", "SECRET-POSTER");
    fontefalha_definir_provedores(1);
    fontefalha_provedor_definir_limite(0, 7);
    fonteregra_definir_regex("1080p|4K");
    const char *order[] = {"Addon B", "Addon A"}; fonteregra_ordem_definir(order, 2);
    fil_registrar("org.test_movie_top", "Top", "Test", "movie", 10);
    fil_registrar("org.test_series_new", "New", "Test", "series", 10);
    fil_mover(1, -1);
    fil_registrar("https://addon.invalid/SECRET-ADDON_movie_top", "Private", "Test", "movie", 10);
    fil_gravar_registro();
    player_leg_estilo_carregar();
    VideoLegendaEstilo style = *player_leg_estilo(); style.tamanho = 160;
    assert(player_leg_estilo_definir(&style, -1));
    int expected[AJ_N]; memcpy(expected, valor, sizeof expected);
    sync_proteger_ajustes_locais(); cycle();
    check(pushes == 1, "settings saved, including first blob for empty account");
    check(strstr(cloud, "untouched\":42") || !strcmp(argv[2], "empty"), "unknown cloud feature preserved");
    const char *shared, *sharedEnd;
    check(ajJsonGet(cloud, cloud + strlen(cloud), "c_settings_v1", &shared, &sharedEnd) &&
          !js_tem(shared, sharedEnd, "c_resolucaoUi"), "display override excluded from shared preferences");
    if (webEdit) {
      // Simulate web edits after the TV uploaded its C snapshot.
      char *updated = malloc(strlen(cloud) + 256); assert(updated);
      sprintf(updated, "{\"selected_theme\":\"JADE\",\"hero_section_enabled\":true,%s", cloud + 1);
      free(cloud); cloud = updated;
      // T071: a edicao do web num nome que so existe na secao layout_settings
      // (o apelido — o camelParaSnake da TV nao o produz).
      const char *ls = strstr(cloud, "\"layout_settings\":{");
      assert(ls);
    }
    char *saved = strdup(cloud);
    sessao_sair(); sync_esquecer_usuario();
    memcpy(valor, valorPadrao, sizeof valor);
    valor[AJ_TEMA] = 0; // Restore onto a fixed theme, without a local accent.
    assert(player_leg_estilo_definir(player_leg_estilo_padrao(), -1));
    fonteregra_perfil_restaurar(1);
    fontefalha_definir_provedores(0); fontefalha_provedor_definir_limite(0, 3);
    check(!strcmp(saved, cloud), "logout leaves cloud intact");
    if (quota) {
      fil_definir_limite(3);
      ajustes_aplicar_blob(cloud);
      pid_t child = fork(); assert(child >= 0);
      if (!child) { execl(argv[0], argv[0], argv[1], "quota-restart", (char *)NULL); _exit(127); }
      int status; assert(waitpid(child, &status, 0) == child);
      check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "row quota persisted before any row save");
    }
    if (webEdit) {
      valor[AJ_TEMA] = 0; // A fixed local theme accepts account theme edits.
      expected[AJ_TEMA] = 8; expected[AJ_HERO] = 0;
    }
    login(); cycle();
    for (int i = 0; i < AJ_N; i++) if (ajustePortavel(i) && !ajLegendaPrincipal(i))
      check(valor[i] == expected[i], CHAVE[i]);
    check(valor[AJ_TEMA] == expected[AJ_TEMA] && valor[AJ_HOME_LAYOUT] == expected[AJ_HOME_LAYOUT] && valor[AJ_IDIOMA] == 4, "appearance/layout/language restored");
    check(valor[AJ_HERO] == expected[AJ_HERO] && valor[AJ_PULAR_ABERTURA] == 0, "player/home settings restored");
    check(valor[AJ_LEG_LINGUA] == 3 && valor[AJ_LEG2_COR] == 2 && player_leg_estilo()->tamanho == 160, "subtitle languages and both styles restored");
    check(valor[AJ_FONTE_UI] == 1, "interface font restored");
    check(valor[AJ_RESOLUCAO] == RES_4K, "same-device display setting restored");
    check(fontefalha_provedores() && fontefalha_provedor_limite(0) == 7, "source fallback preferences restored");
    char first[FR_NOME_MAX]; fonteregra_ordem_nome(0, first, sizeof first);
    check(fonteregra_ordem_n() == 2 && !strcmp(first, "Addon B"), "addon order restored");
    check(!strcmp(fil_chave(0), "org.test_series_new"), "home row order restored");
    check(fil_limite_gravado() == FIL_LIMITE_PADRAO, "home row quota restored from device snapshot");
    check(pushes == 1 && !strcmp(saved, cloud), "login restores without default push");
    if (webEdit) {
      sync_proteger_ajustes_locais(); cycle();
      check(strstr(cloud, "\"selected_theme\":\"JADE\"") &&
            strstr(cloud, "\"hero_section_enabled\":true"), "next TV upload preserves later web edits");
    }
    free(saved);
  } else {
    cloud = strdup("{\"features\":{\"layout_settings\":{\"hero_section_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    char *saved = strdup(cloud);
    editDuringPull = 1; failPull = !strcmp(argv[2], "offline");
    cycle();
    check(pushes == 0 && !strcmp(saved, cloud), "fresh/default login cannot overwrite populated cloud");
    if (failPull) { failPull = 0; cycle(); }
    check(valor[AJ_HERO] == 1 && pushes == 0, "cloud applies before any push, including retry");
    // T071 + S139: os nomes das secoes layout/trailer chegam pelos mesmos
    // caminhos (a busca corre o documento inteiro, o valor vem embrulhado).
    // V_LIGA: blob false = Desligado = 1.
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"modern_sidebar_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"sidebar_collapsed_by_default\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(valor[AJ_RAIL_MODERNA] == 1, "modern_sidebar_enabled false reaches the rail toggle");
    check(valor[AJ_RAIL] == 0, "sidebar_collapsed_by_default true collapses the rail");
    ajustes_aplicar_blob("{\"features\":{\"trailer_settings\":{"
      "\"trailer_delay_seconds\":{\"type\":\"number\",\"value\":12}}}}");
    check(valor[AJ_DET_TRAILER_ESPERA] == 12, "trailer_delay_seconds 12 reaches the detail wait");
    // S129: a lista de telas dos pôsteres (uma chave do web) desce para os
    // sete interruptores; "none" desliga todos.
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"custom_poster_enabled_screens\":{\"type\":\"string\",\"value\":\"home,search\"}}}}");
    check(valor[AJ_PP_TELA_HOME] == 0 && valor[AJ_PP_TELA_BUSCA] == 0 &&
          valor[AJ_PP_TELA_CW] == 1 && valor[AJ_PP_TELA_DETALHE] == 1,
          "custom_poster_enabled_screens drives the seven screen toggles");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"custom_poster_enabled_screens\":{\"type\":\"string\",\"value\":\"none\"}}}}");
    check(valor[AJ_PP_TELA_HOME] == 1 && valor[AJ_PP_TELA_BUSCA] == 1,
          "\"none\" turns every poster screen off");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"custom_poster_enabled_screens\":{\"type\":\"string\",\"value\":"
      "\"continue_watching,collections,library,search,details,tv_recommendations\"}}}}");
    check(valor[AJ_PP_TELA_CW] == 0 && valor[AJ_PP_TELA_HOME] == 1,
          "a missing screen in the list stays off");
    // T071 RT: o blob de 15 chaves V_LIGA — o apply liga/desliga cada uma e o
    // dump mostra o que o ajustesWebBlob produziu (a causa raiz da perda).
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"use_episode_thumbnails_in_cw\":{\"type\":\"boolean\",\"value\":false},"
      "\"blur_continue_watching_next_up\":{\"type\":\"boolean\",\"value\":true},"
      "\"next_up_from_furthest_episode\":{\"type\":\"boolean\",\"value\":false},"
      "\"show_unaired_next_up\":{\"type\":\"boolean\",\"value\":false},"
      "\"blur_unwatched_episodes\":{\"type\":\"boolean\",\"value\":true},"
      "\"detail_page_trailer_button_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"prefer_external_meta_addon_detail\":{\"type\":\"boolean\",\"value\":false},"
      "\"show_full_release_date\":{\"type\":\"boolean\",\"value\":false},"
      "\"catalog_addon_name_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"catalog_type_suffix_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"classic_focus_gradient_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"hide_unreleased_content\":{\"type\":\"boolean\",\"value\":true},"
      "\"random_episode_enabled\":{\"type\":\"boolean\",\"value\":true},"
      "\"hero_section_enabled\":{\"type\":\"boolean\",\"value\":false},"
      "\"poster_labels_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(valor[AJ_CW_THUMB] == 1 && valor[AJ_CW_BLUR_PROX] == 0 &&
          valor[AJ_HERO] == 1 && valor[AJ_ROTULOS] == 0,
          "RT 15 chaves: as V_LIGA viram com o blob");
    // S132: detail_imdb_ratings_visibility (SHOW_ALL / HIDE_UNWATCHED_EPISODES /
    // HIDE_EPISODES / legacy HIDE_ALL / unknown value kept) + helper visibility gate.
    check(ajustes_det_ep_notas_vis() == 0 && ajustes_det_ep_nota_visivel(0) && ajustes_det_ep_nota_visivel(1),
          "S132 default SHOW_ALL shows ratings on watched and unwatched episodes");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"HIDE_UNWATCHED_EPISODES\"}}}}");
    check(ajustes_det_ep_notas_vis() == 1 && !ajustes_det_ep_nota_visivel(0) && ajustes_det_ep_nota_visivel(1),
          "S132 HIDE_UNWATCHED_EPISODES hides unwatched and shows watched");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"HIDE_EPISODES\"}}}}");
    check(ajustes_det_ep_notas_vis() == 2 && !ajustes_det_ep_nota_visivel(0) && !ajustes_det_ep_nota_visivel(1),
          "S132 HIDE_EPISODES hides ratings on all episodes");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"hide_all\"}}}}");
    check(ajustes_det_ep_notas_vis() == 2,
          "S132 legacy HIDE_ALL normalizes to HIDE_EPISODES (case-insensitive)");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"UNKNOWN_FUTURE\"}}}}");
    check(ajustes_det_ep_notas_vis() == 2,
          "S132 unknown string preserves current setting");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"SHOW_ALL\"}}}}");
    check(ajustes_det_ep_notas_vis() == 0 && ajustes_det_ep_nota_visivel(0),
          "S132 SHOW_ALL restores visibility");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      valor[AJ_DET_EP_NOTAS_VIS] = 1;
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"SHOW_ALL\"}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"detail_imdb_ratings_visibility\":{\"type\":\"string\",\"value\":\"HIDE_UNWATCHED_EPISODES\"}"),
            "S132 uploads HIDE_UNWATCHED_EPISODES literal to account blob");
      free(subido); valor[AJ_DET_EP_NOTAS_VIS] = 0; }
    // S134/S131/T142: detail_season_posters_enabled, episode_options_overlay_style
    // (BLUR/ARTWORK/NONE/unknown + upload), e simklRewatchMode local (nao sobe).
    check(!ajustes_det_season_posters(), "S134 default false");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_season_posters_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_det_season_posters(), "S134 detail_season_posters_enabled true applies");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"detail_season_posters_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_det_season_posters(), "S134 detail_season_posters_enabled false applies");
    check(ajustes_det_ep_overlay() == 0, "S131 default BLUR");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"episode_options_overlay_style\":{\"type\":\"string\",\"value\":\"ARTWORK\"}}}}");
    check(ajustes_det_ep_overlay() == 1, "S131 ARTWORK applies");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"episode_options_overlay_style\":{\"type\":\"string\",\"value\":\"none\"}}}}");
    check(ajustes_det_ep_overlay() == 2, "S131 NONE applies (case-insensitive)");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"episode_options_overlay_style\":{\"type\":\"string\",\"value\":\"UNKNOWN_STYLE\"}}}}");
    check(ajustes_det_ep_overlay() == 2, "S131 unknown overlay preserves current value");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      valor[AJ_DET_EP_OVERLAY] = 1;
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"episode_options_overlay_style\":{\"type\":\"string\",\"value\":\"BLUR\"}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"episode_options_overlay_style\":{\"type\":\"string\",\"value\":\"ARTWORK\"}"),
            "S131 uploads ARTWORK literal to account blob");
      free(subido); valor[AJ_DET_EP_OVERLAY] = 0; }
    check(somenteDesteAparelho(AJ_S_REVER) && !strcmp(CHAVE[AJ_S_REVER], "simklRewatchMode"),
          "T142 simklRewatchMode persists locally without syncing to web account blob");
    // S252: show_meta_comments (default true = 0 em V_LIGA) syncs both ways.
    check(ajustes_meta_comentarios(), "S252 default showMetaComments is on (true)");
    ajustes_aplicar_blob("{\"features\":{\"trakt_settings\":{"
      "\"show_meta_comments\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_meta_comentarios(), "S252 show_meta_comments false turns comments off");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"trakt_settings\":{"
            "\"show_meta_comments\":{\"type\":\"boolean\",\"value\":true}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"show_meta_comments\":{\"type\":\"boolean\",\"value\":false}"),
            "S252 uploads show_meta_comments false to account blob");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"trakt_settings\":{"
      "\"show_meta_comments\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_meta_comentarios(), "S252 show_meta_comments true restores comments");
    // S115: always_show_landscape_clearlogo (default false = 1 em V_LIGA) syncs both ways.
    check(!ajustes_clearlogo_deitado(), "S115 default alwaysShowLandscapeClearlogo is false");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"always_show_landscape_clearlogo\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_clearlogo_deitado(), "S115 always_show_landscape_clearlogo true turns clearlogo mode on");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"always_show_landscape_clearlogo\":{\"type\":\"boolean\",\"value\":false}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"always_show_landscape_clearlogo\":{\"type\":\"boolean\",\"value\":true}"),
            "S115 uploads always_show_landscape_clearlogo true to account blob");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"always_show_landscape_clearlogo\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_clearlogo_deitado(), "S115 always_show_landscape_clearlogo false restores default");
    // S165: show_library_badge (default true = 0 em V_LIGA) syncs both ways.
    check(ajustes_selo_biblioteca(), "S165 default showLibraryBadge is true");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"show_library_badge\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_selo_biblioteca(), "S165 show_library_badge false hides bookmark badge");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"show_library_badge\":{\"type\":\"boolean\",\"value\":true}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"show_library_badge\":{\"type\":\"boolean\",\"value\":false}"),
            "S165 uploads show_library_badge false to account blob");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"show_library_badge\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_selo_biblioteca(), "S165 show_library_badge true restores default");
    // S202/S203: next_episode_threshold_mode syncs as string literal; pct/min stay device-local.
    check(ajustes_proximo_limiar_modo() == 0, "S202 default nextEpisodeThresholdMode is PERCENTAGE");
    check(ajustes_proximo_limiar_pct() == 99.0, "S202/S203 default percent is 99.0");
    check(ajustes_proximo_limiar_min() == 2.0, "S202/S203 default minutes before end is 2.0");
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"next_episode_threshold_mode\":{\"type\":\"string\",\"value\":\"MINUTES_BEFORE_END\"}}}}");
    check(ajustes_proximo_limiar_modo() == 1, "S202 MINUTES_BEFORE_END applies");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"player_settings\":{"
            "\"next_episode_threshold_mode\":{\"type\":\"string\",\"value\":\"PERCENTAGE\"}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"next_episode_threshold_mode\":{\"type\":\"string\",\"value\":\"MINUTES_BEFORE_END\"}"),
            "S202 uploads next_episode_threshold_mode MINUTES_BEFORE_END");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"next_episode_threshold_mode\":{\"type\":\"string\",\"value\":\"PERCENTAGE\"}}}}");
    check(ajustes_proximo_limiar_modo() == 0, "S202 PERCENTAGE restores default");
    // S166: show_premieres_in_cw (default true = 0 em V_LIGA) syncs both ways.
    check(ajustes_cw_estreias(), "S166 default showPremieresInCw is true");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"show_premieres_in_cw\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_cw_estreias(), "S166 show_premieres_in_cw false disables premieres");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"show_premieres_in_cw\":{\"type\":\"boolean\",\"value\":true}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"show_premieres_in_cw\":{\"type\":\"boolean\",\"value\":false}"),
            "S166 uploads show_premieres_in_cw false to account blob");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"show_premieres_in_cw\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_cw_estreias(), "S166 show_premieres_in_cw true restores default");
    // S200: show_player_loading_status (default true = 0 em V_LIGA) syncs both ways.
    check(ajustes_plr_status_carga(), "S200 default showPlayerLoadingStatus is true");
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"show_player_loading_status\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_plr_status_carga(), "S200 show_player_loading_status false disables status");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"player_settings\":{"
            "\"show_player_loading_status\":{\"type\":\"boolean\",\"value\":true}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"show_player_loading_status\":{\"type\":\"boolean\",\"value\":false}"),
            "S200 uploads show_player_loading_status false");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"show_player_loading_status\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_plr_status_carga(), "S200 show_player_loading_status true restores default");
    // S069: tmdb_modern_home_enabled (default false = 1 em V_LIGA) syncs both ways.
    check(!ajustes_tmdb_moderno(), "S069 default tmdbModernHomeEnabled is false");
    ajustes_aplicar_blob("{\"features\":{\"tmdb_settings\":{"
      "\"tmdb_modern_home_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_tmdb_moderno(), "S069 tmdb_modern_home_enabled true enables setting");
    ajustes_aplicar_blob("{\"features\":{\"tmdb_settings\":{"
      "\"tmdb_modern_home_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_tmdb_moderno(), "S069 tmdb_modern_home_enabled false restores default");
    // S141: trailer_subtitles_enabled (default false = 1 em V_LIGA) syncs both ways.
    check(!ajustes_trailer_legendas(), "S141 default trailerSubtitlesEnabled is false");
    ajustes_aplicar_blob("{\"features\":{\"trailer_settings\":{"
      "\"trailer_subtitles_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_trailer_legendas(), "S141 trailer_subtitles_enabled true enables subtitles");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"trailer_settings\":{"
            "\"trailer_subtitles_enabled\":{\"type\":\"boolean\",\"value\":false}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"trailer_subtitles_enabled\":{\"type\":\"boolean\",\"value\":true}"),
            "S141 uploads trailer_subtitles_enabled true");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"trailer_settings\":{"
      "\"trailer_subtitles_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_trailer_legendas(), "S141 trailer_subtitles_enabled false restores default");
    // S220/S221: still_watching_enabled syncs both ways; threshold (2..6) stays device-local.
    check(!ajustes_ainda_assistindo(), "S220 default stillWatchingEnabled is false");
    check(ajustes_ainda_limiar() == 3, "S221 default stillWatchingEpisodeThreshold is 3");
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"still_watching_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_ainda_assistindo(), "S220 still_watching_enabled true enables prompt");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"player_settings\":{"
            "\"still_watching_enabled\":{\"type\":\"boolean\",\"value\":false}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"still_watching_enabled\":{\"type\":\"boolean\",\"value\":true}"),
            "S220 uploads still_watching_enabled true");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"still_watching_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_ainda_assistindo(), "S220 still_watching_enabled false restores default");
    // S195/S194: exo_chapters_enabled syncs both ways; chapterTitleEnabled stays device-local.
    check(!ajustes_capitulos(), "S195 default exoChaptersEnabled is false");
    check(ajustes_capitulo_titulo(), "S194 default chapterTitleEnabled is true");
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"exo_chapters_enabled\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_capitulos(), "S195 exo_chapters_enabled true enables chapters");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"player_settings\":{"
            "\"exo_chapters_enabled\":{\"type\":\"boolean\",\"value\":false}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"exo_chapters_enabled\":{\"type\":\"boolean\",\"value\":true}"),
            "S195 uploads exo_chapters_enabled true");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"player_settings\":{"
      "\"exo_chapters_enabled\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_capitulos(), "S195 exo_chapters_enabled false restores default");
    // S145/S146/S137: focused-poster handoff, mute, and detail background trailer.
    check(!ajustes_poster_trailer_continua(), "S145 default focusedPosterTrailerContinueInDetails is false");
    check(ajustes_poster_trailer_mudo(), "S146 default focusedPosterBackdropTrailerMuted is true");
    check(!ajustes_trailer_fundo(), "S137 default trailerPlayInBackground is false");
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"focused_poster_trailer_continue_in_details\":{\"type\":\"boolean\",\"value\":true},"
      "\"focused_poster_backdrop_trailer_muted\":{\"type\":\"boolean\",\"value\":false}},"
      "\"trailer_settings\":{"
      "\"trailer_play_in_background\":{\"type\":\"boolean\",\"value\":true}}}}");
    check(ajustes_poster_trailer_continua(), "S145 layout_settings enables handoff");
    check(!ajustes_poster_trailer_mudo(), "S146 layout_settings unmutes focused poster trailer");
    check(ajustes_trailer_fundo(), "S137 trailer_settings enables background mode");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"layout_settings\":{"
            "\"focused_poster_trailer_continue_in_details\":{\"type\":\"boolean\",\"value\":false},"
            "\"focused_poster_backdrop_trailer_muted\":{\"type\":\"boolean\",\"value\":true}},"
            "\"trailer_settings\":{"
            "\"trailer_play_in_background\":{\"type\":\"boolean\",\"value\":false}}}}", &subido) >= 1 &&
            subido &&
            strstr(subido, "\"focused_poster_trailer_continue_in_details\":{\"type\":\"boolean\",\"value\":true}") &&
            strstr(subido, "\"focused_poster_backdrop_trailer_muted\":{\"type\":\"boolean\",\"value\":false}") &&
            strstr(subido, "\"trailer_play_in_background\":{\"type\":\"boolean\",\"value\":true}"),
            "S145/S146/S137 upload updated trailer booleans");
      free(subido); }
    ajustes_aplicar_blob("{\"features\":{\"layout_settings\":{"
      "\"focused_poster_trailer_continue_in_details\":{\"type\":\"boolean\",\"value\":false},"
      "\"focused_poster_backdrop_trailer_muted\":{\"type\":\"boolean\",\"value\":true}},"
      "\"trailer_settings\":{"
      "\"trailer_play_in_background\":{\"type\":\"boolean\",\"value\":false}}}}");
    check(!ajustes_poster_trailer_continua() && ajustes_poster_trailer_mudo() && !ajustes_trailer_fundo(),
          "S145/S146/S137 restore defaults");
    // S224: autoSyncToleranceMs defaults to 300 ms, stays per-profile/local (absent from player_settings blob).
    check(ajustes_legenda_sync_tolerancia_ms() == 300, "S224 default autoSyncToleranceMs is 300 ms");
    check(somenteDesteAparelho(AJ_LEG_SYNC_TOLERANCIA), "S224 stays out of web player_settings blob");
    check(dePerfil(AJ_LEG_SYNC_TOLERANCIA), "S224 is profile-scoped");
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      ajustes_mesclar_blob("{\"features\":{\"player_settings\":{}}}", &subido);
      check(!subido || (!strstr(subido, "autoSyncToleranceMs") &&
                        !strstr(subido, "auto_sync_tolerance")),
            "S224 does not invent player_settings keys in web blob");
      free(subido); }
    { char *subido = NULL;
      extern int ajustes_mesclar_blob(const char *, char **);
      check(ajustes_mesclar_blob("{\"features\":{\"trailer_settings\":{"
            "\"trailer_delay_seconds\":{\"type\":\"number\",\"value\":12}}}}", &subido) >= 1 &&
            subido && strstr(subido, "\"trailer_delay_seconds\":{\"type\":\"number\",\"value\":12}") &&
            !strstr(subido, "\"value\":70"),
            "the TV uploads trailer_delay_seconds in seconds, not deciseconds");
      free(subido); }
    free(saved);
  }
  if (!strcmp(argv[2], "roundtrip")) {
    for (int i = 0; i < AJ_N; i++)
      if (CHAVE[i] && CHAVE[i][0] != '-' &&
          (OPCOES[i].tipo == OP_ESCOLHA || OPCOES[i].tipo == OP_NUMERO))
        printf("%s: %s\n", ajustePortavel(i) ? "SYNC_KEY" : "DEVICE_KEY", CHAVE[i]);
  }
  printf("PASS: %s\n", argv[2]); free(cloud); return 0;
}
#endif
