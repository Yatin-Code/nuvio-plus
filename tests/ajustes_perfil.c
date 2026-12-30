// AJUSTES POR PERFIL NESTA TV (ajustes_perfil_guardar/_restaurar/_esquecer).
//
// A troca de perfil guarda os ajustes do perfil que sai e devolve os do que
// entra (sync_trocar_perfil). O que este teste prova, sem SDL na tela:
//   1. a copia leva o que e DO PERFIL e volta igual;
//   2. o que e DESTE APARELHO (superficie 4K) nao entra na copia: trocar de
//      perfil nunca muda o que descreve a TV;
//   3. perfil sem copia devolve 0 e nao mexe em nada (quem chama decide partir
//      do principal);
//   4. o logout apaga as copias.
#include "../src/ajustes.c"
#include "nvtmp.h"
#include <assert.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  char dir[NVT_MAX]; nvt_set(dir, sizeof dir, "/nuvio-aj-perfil-XXXXXX");
  assert(mkdtemp(dir));
  setenv("NUVIO_DADOS", dir, 1);
  dados_iniciar(dir);
  ajustes_dir(dir);
  // Sem ajustes.txt, "Usar os addons do perfil principal" nasce DESLIGADO
  // (dono, 09/10: cada perfil com os seus addons por padrao).
  assert(ajustes_addons_do_principal() == 0);

#ifdef NV_TPK_NUVIO_HOME
  // A ratings key is not an authenticated tracking account.
  assert(!extras_mdblist_tem_chave());
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Ratings not configured"));
  assert(!strcmp(clone02TrackingSubtituloLinha(TRACK_MDBLIST), "Ratings only; tracking is not connected."));
  extras_definir_chave("fixture-key");
  valor[AJ_MDB_LIGADO] = 0;
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Ratings enabled"));
  valor[AJ_MDB_LIGADO] = 1;
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Ratings disabled"));
  valor[AJ_MDB_LIGADO] = valorPadrao[AJ_MDB_LIGADO];

  // AMOLED belongs to the active profile and uses theme_settings account keys.
  assert(!ajustes_amoled_mode() && !ajustes_amoled_surfaces_mode());
  assert(dePerfil(AJ_AMOLED_MODE) && dePerfil(AJ_AMOLED_SURFACES));
  ajustes_aplicar_blob("{\"features\":{\"theme_settings\":{\"amoled_mode\":{\"type\":\"boolean\",\"value\":true},\"amoled_surfaces_mode\":{\"type\":\"boolean\",\"value\":true}}}}");
  assert(ajustes_amoled_mode() && ajustes_amoled_surfaces_mode());
  ajustes_perfil_guardar(10);
  ajustes_perfil_padrao();
  assert(!ajustes_amoled_mode() && !ajustes_amoled_surfaces_mode());
  ajustes_perfil_guardar(11);
  assert(ajustes_perfil_restaurar(10));
  assert(ajustes_amoled_mode() && ajustes_amoled_surfaces_mode());
  { char *merged = NULL;
    ajustes_mesclar_blob("{\"features\":{\"theme_settings\":{\"amoled_mode\":{\"type\":\"boolean\",\"value\":false},\"amoled_surfaces_mode\":{\"type\":\"boolean\",\"value\":false}}}}", &merged);
    assert(merged && strstr(merged, "\"amoled_mode\":{\"type\":\"boolean\",\"value\":true}") && strstr(merged, "\"amoled_surfaces_mode\":{\"type\":\"boolean\",\"value\":true}"));
    free(merged); }
  // A namesake in an unrelated feature must not shadow or be rewritten.
  { const char *conflict = "{\"features\":{\"other\":{\"amoled_mode\":true},\"theme_settings\":{\"amoled_mode\":false}}}";
    char *merged = NULL;
    ajustes_aplicar_blob(conflict); assert(!ajustes_amoled_mode());
    valor[AJ_AMOLED_MODE] = 0;
    ajustes_mesclar_blob(conflict, &merged);
    assert(merged && strstr(merged, "\"other\":{\"amoled_mode\":true}") && strstr(merged, "\"theme_settings\":{\"amoled_mode\":true"));
    free(merged);
  }
  // Missing keys are inserted inside theme_settings without deleting neighbours.
  { const char *cases[] = {"{}", "{\"features\":{}}", "{\"features\":{\"theme_settings\":{\"unknown\":42}}}"};
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
      char *merged = NULL; const char *v, *f;
      ajustes_mesclar_blob(cases[i], &merged);
      assert(merged && experienciaAchar(merged, merged + strlen(merged), "theme_settings", "amoled_mode", &v, &f) && f-v == 4 && !strncmp(v, "true", 4));
      assert(experienciaAchar(merged, merged + strlen(merged), "theme_settings", "amoled_surfaces_mode", &v, &f) && f-v == 4 && !strncmp(v, "true", 4));
      if (i == 2) assert(strstr(merged, "\"unknown\":42"));
      free(merged);
    }
  }
  { char *merged = NULL;
    const char *mixed = "{\"features\":{\"theme_settings\":{\"amoled_mode\":null,\"unknown\":42}}}";
    ajustes_mesclar_blob(mixed, &merged);
    assert(merged && strstr(merged, "\"amoled_mode\":null") && strstr(merged, "\"unknown\":42") && strstr(merged, "\"amoled_surfaces_mode\":{"));
    free(merged);
  }
  { char *merged = NULL;
    const char *unknown = "{\"features\":{\"theme_settings\":{\"amoled_mode\":{\"nested\":{\"value\":false}}}}}";
    ajustes_mesclar_blob(unknown, &merged);
    assert(merged && strstr(merged, "\"amoled_mode\":{\"nested\":{\"value\":false}}"));
    free(merged);
  }
  { char *merged = NULL;
    const char *unknown = "{\"features\":{\"theme_settings\":{\"amoled_mode\":1}}}";
    ajustes_aplicar_blob(unknown); assert(ajustes_amoled_mode());
    ajustes_mesclar_blob(unknown, &merged);
    assert(merged && strstr(merged, "\"amoled_mode\":1"));
    free(merged);
  }
  assert(ajustes_perfil_restaurar(11));
  assert(!ajustes_amoled_mode() && !ajustes_amoled_surfaces_mode());

#endif

  // Sincronia automática: persiste nesta TV, sem importar/exportar pela conta.
  assert(ajustes_legenda_sync_auto());
  mudarValor(AJ_LEG_SYNC_AUTO, 1); assert(!ajustes_legenda_sync_auto());
  valor[AJ_LEG_SYNC_AUTO] = 0;
  ajustes_dir(dir); assert(!ajustes_legenda_sync_auto());
  ajustes_aplicar_blob("{\"legendaSyncAutoLocal\":0}");
  assert(!ajustes_legenda_sync_auto() && !dePerfil(AJ_LEG_SYNC_AUTO));
  { char *blob = NULL;
    ajustes_mesclar_blob("{}", &blob);
    assert(!blob || !strstr(blob, "\"legendaSyncAutoLocal\"")); free(blob); }

  // Perfil 1: destaque desligado, 4K pedido. 2.0.2: ele manda o historico so
  // para o Simkl e nao quer o social; o perfil 2 e o contrario.
  valor[AJ_BIB_HOME] = 0; // Profile 1 shows the Library row.
  valor[AJ_CW_FONTE] = AJ_CWF_SIMKL;
  valor[AJ_SALVOS_DEST] = AJ_SALVOS_SIMKL;
  valor[AJ_HIST_CONTA] = 1;     // Desligado
  valor[AJ_SOCIAL] = 1;         // Desligado
  valor[AJ_HERO] = 1;
  valor[AJ_RESOLUCAO] = RES_4K;
  valor[AJ_ADDONS_PRINCIPAL] = 0;
  ajustes_definir_ocultar_filmes_vistos(1);
  ajustes_perfil_guardar(1);

  // O perfil 2 mexe nas duas coisas.
  valor[AJ_BIB_HOME] = 1; // Profile 2 hides it.
  valor[AJ_CW_FONTE] = AJ_CWF_CONTA;
  valor[AJ_SALVOS_DEST] = AJ_SALVOS_LOCAL;
  valor[AJ_HIST_CONTA] = 0;
  valor[AJ_SOCIAL] = 0;
  valor[AJ_HERO] = 0;
  valor[AJ_RESOLUCAO] = 0;
  valor[AJ_ADDONS_PRINCIPAL] = 1;
  ajustes_definir_ocultar_filmes_vistos(0);
  ajustes_perfil_guardar(2);

  // Volta ao 1: o destaque dele volta, a TV continua como esta.
  assert(ajustes_perfil_restaurar(1) == 1);
  assert(valor[AJ_HERO] == 1);
  assert(ajustes_bib_home());
  assert(valor[AJ_RESOLUCAO] == 0);
  assert(valor[AJ_ADDONS_PRINCIPAL] == 1);   // ajuste desta TV, nao do perfil
  assert(valor[AJ_CW_FONTE] == AJ_CWF_SIMKL && valor[AJ_SALVOS_DEST] == AJ_SALVOS_SIMKL);
  assert(!ajustes_hist_conta() && !ajustes_social());
  assert(ajustes_ocultar_filmes_vistos());

  // E o 2 de novo.
  assert(ajustes_perfil_restaurar(2) == 1);
  assert(valor[AJ_HERO] == 0);
  assert(!ajustes_bib_home());
  assert(valor[AJ_CW_FONTE] == AJ_CWF_CONTA && valor[AJ_SALVOS_DEST] == AJ_SALVOS_LOCAL);
  assert(ajustes_hist_conta() && ajustes_social());
  assert(!ajustes_ocultar_filmes_vistos());

  // Session reset clears the outgoing preference; reload restores its owner.
  ajustes_definir_ocultar_filmes_vistos(1);
  valor[AJ_BIB_HOME] = 0;
  ajustes_perfil_padrao();
  assert(!ajustes_bib_home());
  assert(!ajustes_ocultar_filmes_vistos());
  assert(ajustes_perfil_restaurar(3) == 0);
  assert(!ajustes_ocultar_filmes_vistos());
  assert(ajustes_perfil_restaurar(1) == 1);
  assert(ajustes_ocultar_filmes_vistos());
  ajustes_aplicar_blob("{\"hideWatchedMoviesLocal\":1}");
  assert(ajustes_ocultar_filmes_vistos());
  { char *localBlob = NULL;
    ajustes_mesclar_blob("{}", &localBlob);
    assert(localBlob && strstr(localBlob, "c_hideWatchedMoviesLocal"));
    free(localBlob); }

  // Perfil nunca usado aqui: nada muda.
  valor[AJ_HERO] = 1;
  assert(ajustes_perfil_restaurar(3) == 0);
  assert(valor[AJ_HERO] == 1);

  // #461: copia gravada ANTES da chave menuTopoLocal. O perfil 1 ligou o topo;
  // trocar para o 2 (arquivo antigo) tem de voltar ao padrao 0, e nao herdar o 1.
  valor[AJ_MENU_TOPO] = 1;
  valor[AJ_BIB_HOME] = 0; // Old profile copy must not inherit this on-state.
  { char *t = dados_ler("ajustes-p2.txt"), *l; FILE *f;
    char nome[600], buf[AJ_N * 56]; size_t u = 0;
    assert(t);
    for (l = t; *l; ) {
      char *fim = strchr(l, '\n'); size_t n = fim ? (size_t)(fim - l + 1) : strlen(l);
      if (strncmp(l, "menuTopoLocal ", 14) && strncmp(l, "libraryRowLocal ", 16)) { memcpy(buf + u, l, n); u += n; }
      if (!fim) break; l = fim + 1;
    }
    buf[u] = 0; free(t);
    snprintf(nome, sizeof nome, "%s/ajustes-p2.txt", dir);
    f = fopen(nome, "w"); assert(f); fputs(buf, f); fclose(f); }
  assert(ajustes_perfil_restaurar(2) == 1);
  assert(valor[AJ_MENU_TOPO] == 0);
  assert(ajustes_menu_topo() == 0);
  assert(!ajustes_bib_home());
  // A malformed older file must not retain the previous profile's choice.
  assert(dados_gravar("ajustes-p2.txt", "libraryRowLocal 99\n"));
  valor[AJ_BIB_HOME] = 0;
  assert(ajustes_perfil_restaurar(2) == 1);
  assert(!ajustes_bib_home());

  // A copia nao carrega linha de aparelho nem chave local com "-".
  { char *t = dados_ler("ajustes-p1.txt");
    assert(t);
    assert(!strstr(t, CHAVE[AJ_RESOLUCAO]));
    assert(!strstr(t, CHAVE[AJ_LEG_SYNC_AUTO]));
    assert(!strstr(t, CHAVE[AJ_ADDONS_PRINCIPAL]));
    assert(!strstr(t, "\n-") && t[0] != '-');
    assert(strstr(t, CHAVE[AJ_HERO]));
    assert(strstr(t, "hideWatchedMoviesLocal 0\n"));
    assert(strstr(t, "libraryRowLocal 0\n"));
    free(t); }

  // An older or foreign client may upload device-only keys. Pull must
  // protect the same settings that export and profile copies protect.
  valor[AJ_TEX_MB] = 1;
  valor[AJ_QUALIDADE_IMG] = 1;
  valor[AJ_GPU_EFEITOS] = 1;
  valor[AJ_HERO] = 1;
  char blob[1024];
  snprintf(blob, sizeof blob,
           "{\"%s\":2,\"%s\":0,\"%s\":0,\"%s\":0}",
           CHAVE[AJ_TEX_MB], CHAVE[AJ_QUALIDADE_IMG],
           CHAVE[AJ_GPU_EFEITOS], CHAVE[AJ_HERO]);
  ajustes_aplicar_blob(blob);
  assert(valor[AJ_TEX_MB] == 1);
  assert(valor[AJ_QUALIDADE_IMG] == 1);
  assert(valor[AJ_GPU_EFEITOS] == 1);
  assert(valor[AJ_HERO] == 0);  // Person preference still follows the account.

  // Arquivos privados dos provedores (conta + perfil) saem no logout; os
  // compartilhados e o que nao termina em -pN.txt ficam.
  static const char *const privados[] = {
    "debrid-conta_x-p1.txt", "debrid-conta_x-p12.txt", "provider-scope-conta_x-p2.txt",
    "fontefalha-conta_x-p3.txt", "fontesmortas-00ff00ff00ff00ff-p1.txt",
    "debrid-conta_x-p1.txt.tmp" };
  static const char *const ficam[] = { "debrid.txt", "fontefalha.txt", "fontesmortas.txt",
                                       "debrid-conta_x.txt", "outra-conta_x-p1.txt" };
  for (size_t i = 0; i < sizeof privados / sizeof *privados; i++)
    assert(dados_gravar(privados[i], "x\n"));
  for (size_t i = 0; i < sizeof ficam / sizeof *ficam; i++)
    assert(dados_gravar(ficam[i], "x\n"));

  // Logout: nenhuma copia sobra.
  ajustes_perfil_esquecer();
  for (size_t i = 0; i < sizeof privados / sizeof *privados; i++) {
    char *t = dados_ler(privados[i]);
    assert(!t);
  }
  for (size_t i = 0; i < sizeof ficam / sizeof *ficam; i++) {
    char *t = dados_ler(ficam[i]);
    assert(t); free(t);
  }
  assert(ajustes_perfil_restaurar(1) == 0);
  assert(ajustes_perfil_restaurar(2) == 0);

  puts("ajustes_perfil: tudo ok");
  return 0;
}
