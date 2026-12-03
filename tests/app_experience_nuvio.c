// CHECKPOINT 11.2 — o estado da experiencia/layout POR PERFIL e a rota de
// primeira execucao: o que chooseMode/chooseLayout gravam
// (experienceModeSelectionScreen.js:65-96), a rota oficial
// (experienceModeRouting.js:5-23) e as duas bordas do blob de ajustes
// (experienciaAplicarBlob/experienciaMesclar, em ajustes.c).
//
// ../src/experiencia.c e INCLUIDO pelo teste (o padrao do clone01: alcancar o
// modulo inteiro). src/ajustes.c nao pode ser incluido (a tabela inteira de
// opcoes) — o tests/app_experience_nuvio.sh o recompila POR MODO, para o teste
// exercitar as bordas guardadas do modo e nao as do Legacy.
//
// NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Compilado com e sem
// NV_TPK_NUVIO_HOME.
#include "../src/experiencia.c"
#include "../src/ajustes.h"
#include "../src/addons.h"
#include "../src/dados.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// As features oficiais no formato medido na TV
// ({"version":1,"features":{...}}, valor embrulhado em {type,value}).
// BLOB_EXP_SO: so as quatro chaves da experiencia/layout, com um `mode`
// ARMADILHA em OUTRA feature ANTES delas — a busca tem de ser escopada na
// feature, ou a armadilha entra no lugar do modo.
static const char *BLOB_EXP_SO =
  "{\"version\":1,\"features\":{"
  "\"outra_feature\":{\"mode\":{\"type\":\"string\",\"value\":\"ARMADILHA\"}},"
  "\"layout_settings\":{"
    "\"selected_layout\":{\"type\":\"string\",\"value\":\"GRID\"},"
    "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}},"
  "\"experience_settings\":{"
    "\"mode\":{\"type\":\"string\",\"value\":\"ESSENTIAL\"},"
    "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":true}}}}";

// BLOB_CHEIO: as mesmas quatro, mais uma chave de tabela da MESMA feature
// (hero_section_enabled) — a costura nao pode derrubar o vizinho.
static const char *BLOB_CHEIO =
  "{\"version\":1,\"features\":{"
  "\"outra_feature\":{\"mode\":{\"type\":\"string\",\"value\":\"ARMADILHA\"}},"
  "\"layout_settings\":{"
    "\"hero_section_enabled\":{\"type\":\"boolean\",\"value\":true},"
    "\"selected_layout\":{\"type\":\"string\",\"value\":\"GRID\"},"
    "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}},"
  "\"experience_settings\":{"
    "\"mode\":{\"type\":\"string\",\"value\":\"ESSENTIAL\"},"
    "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":true}}}}";

// Blob sem as duas features: nada da experiencia pode ser CRIADO nele.
static const char *BLOB_SEM_EXPERIENCIA =
  "{\"version\":1,\"features\":{"
  "\"outra_feature\":{\"mode\":{\"type\":\"string\",\"value\":\"ARMADILHA\"}}}}";

#ifdef NV_TPK_NUVIO_HOME
static SDL_Event tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  return e;
}
#endif

int main(void) {
  // --- ISOLAMENTO (antes de qualquer escrita) --------------------------------
  {
    const char *esperado = getenv("NUVIO_DADOS");
    assert(esperado && esperado[0]);
    dados_iniciar(".");
    if (strcmp(dados_dir(), esperado)) {
      printf("FALHA: dados_dir() e [%s], esperado [%s]. Abortando ANTES de escrever.\n",
             dados_dir(), esperado);
      return 1;
    }
  }
#ifndef NV_TPK_NUVIO_HOME
  // LEGACY: as chaves da experiencia/layout nao sao opcoes da tabela — o blob
  // delas nao aplica nada, e a costura nao reescreve nem cria chave nenhuma
  // delas (o patch c_settings_v1 do proprio merge continua entrando, como
  // sempre entrou).
  assert(ajustes_aplicar_blob(BLOB_EXP_SO) == 0);
  {
    char *out = NULL;
    int m = ajustes_mesclar_blob(BLOB_SEM_EXPERIENCIA, &out);
    assert(m == 1 && out);
    assert(strstr(out, "\"ARMADILHA\""));
    assert(!strstr(out, "\"selected_layout\":"));   // continuou exatamente como estava
    free(out);
  }
  printf("PASS app_experience legacy smoke\n");
  return 0;
#else
  // --- ROTA: SEM ESCOLHA -> A PROPRIA TELA (routing.js:10-12) ----------------
  experiencia_perfil_carregar(0);
  assert(experiencia_modo() == EXP_MODO_NENHUM && !experiencia_layout_gravado());
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_NENHUMA);
  assert(addons_n() == 0);   // a lista de addons do teste comeca vazia
  assert(experiencia_rota() == EXP_ROTA_ESCOLHA);

  // --- ROTA: SO O LAYOUT ESCOLHIDO E "ADVANCED" EFETIVO (routing.js:8) -------
  experiencia_perfil_carregar(0);
  assert(experiencia_conta_aplicar(EXP_MODO_NENHUM, 0, 0, 0,
                                   EXP_ESCOLHA_CLASSICO, 1, 1, 1) == 2);
  assert(experiencia_modo() == EXP_MODO_NENHUM &&
         experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO &&
         experiencia_layout_gravado() == 1);
  assert(experiencia_rota() == EXP_ROTA_HOME);

  // --- ROTA: ESSENTIAL SEM ADDON VAI AO SETUP; O DESPREZO VOLTA PARA A HOME --
  // (routing.js:13-19; o setup oficial e a etapa 13 — a tela essencial.c abre
  // por EXP_ROTA_ADDONS, e o app.c que decide a TELA; os valores da rota nao
  // mudam com o checkpoint 13).
  experiencia_perfil_carregar(0);
  assert(experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 0, 0, 0, 0, 0, 0) == 1);
  assert(experiencia_rota() == EXP_ROTA_ADDONS);
  assert(experiencia_conta_aplicar(0, 0, 1, 1, 0, 0, 0, 0) == 1);
  assert(experiencia_rota() == EXP_ROTA_HOME);

  // --- A ESCOLHA DA TELA GRAVA O PERFIL (chooseLayout :84-86) ----------------
  experiencia_perfil_carregar(7);
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }    // Advanced
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }   // -> layout
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }    // Classic
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_escolhido() && experiencia_escolha() == EXP_ESCOLHA_CLASSICO);
  experiencia_escolher_layout(EXP_ESCOLHA_CLASSICO);   // o que o app.c faz
  assert(experiencia_modo() == EXP_MODO_AVANCADO &&
         experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO &&
         experiencia_layout_gravado() == 1);
  assert(!ajustes_home_layout_grid_oficial());
  assert(experiencia_rota() == EXP_ROTA_HOME);
  // SOBREVIVE A RELER DO DISCO (o arranque seguinte).
  experiencia_perfil_carregar(7);
  assert(experiencia_modo() == EXP_MODO_AVANCADO &&
         experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO &&
         experiencia_layout_gravado() == 1);

  // --- ESSENCIAL GRAVA modern + ESSENTIAL (chooseMode :68-70) ----------------
  experiencia_perfil_carregar(7);
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }   // Essential
  assert(experiencia_escolhido() && experiencia_escolha() == EXP_ESCOLHA_ESSENCIAL);
  experiencia_escolher_essencial();
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_layout_oficial() == EXP_ESCOLHA_MODERNO &&
         experiencia_layout_gravado() == 1);
  assert(experiencia_rota() == EXP_ROTA_ADDONS);   // sem addons configurados

  // --- O BLOB DA CONTA APLICA (as duas features, e so elas) ------------------
  experiencia_perfil_carregar(0);
  {
    int aplicado = ajustes_aplicar_blob(BLOB_EXP_SO);
    printf("app_experience: blob aplicou %d; modo %d desprezado %d layout %d gravado %d\n",
           aplicado, experiencia_modo(), experiencia_addon_desprezado(),
           experiencia_layout_oficial(), experiencia_layout_gravado());
    fflush(stdout);
    assert(aplicado == 4);
  }
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_addon_desprezado() == 1 &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE &&
         experiencia_layout_gravado() == 1);
  assert(experiencia_rota() == EXP_ROTA_HOME);   // o desprezo da conta vale
  // Blob sem as features: nada muda (e a armadilha de outra feature nao entra).
  assert(ajustes_aplicar_blob(BLOB_SEM_EXPERIENCIA) == 0);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE);

  // --- O BLOB APLICADO GRAVA O ARQUIVO DO PERFIL -----------------------------
  experiencia_perfil_carregar(8);   // perfil sem arquivo: estado unset
  assert(ajustes_aplicar_blob(BLOB_CHEIO) >= 4);
  experiencia_perfil_carregar(8);
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL &&
         experiencia_layout_oficial() == EXP_ESCOLHA_GRADE &&
         experiencia_addon_desprezado() == 1);
  assert(ajustes_home_layout_grid_oficial());
  assert(!ajustes_home_layout_classico_oficial());
  {
    char nome[40], *t;
    snprintf(nome, sizeof nome, "experiencia-p%d.txt", 8);
    t = dados_ler(nome);
    assert(t && strstr(t, "modo 1") && strstr(t, "layout 2") && strstr(t, "gravado 1"));
    free(t);
  }

  // --- A COSTURA REESCREVE SO CHAVE QUE JA EXISTE, E NAO DERRUBA O VIZINHO ---
  experiencia_perfil_carregar(7);
  experiencia_escolher_layout(EXP_ESCOLHA_CLASSICO);   // ADVANCED + classic
  {
    char *out = NULL;
    int m = ajustes_mesclar_blob(BLOB_CHEIO, &out);
    assert(m > 0 && out);
    assert(strstr(out, "\"value\":\"ADVANCED\""));   // mode
    assert(strstr(out, "\"value\":\"CLASSIC\""));    // selected_layout
    assert(strstr(out, "\"value\":false"));          // addon_setup_skipped
    assert(strstr(out, "\"hero_section_enabled\"")); // o vizinho fica
    free(out);
  }
  // Base SEM as features: as duas sao CRIADAS com o export inteiro, no formato
  // {type,value} do encodeFeaturePayload, e o vizinho desconhecido fica
  // (contrato do buildOutgoingBlob, profileSettingsSyncServiceHelpers-05:97-119).
  {
    char *out = NULL;
    int m = ajustes_mesclar_blob(BLOB_SEM_EXPERIENCIA, &out);
    assert(m >= 1 && out);   // as criacoes + o patch c_settings_v1, como sempre
    assert(strstr(out, "\"ARMADILHA\""));
    assert(strstr(out,
      "\"experience_settings\":{\"mode\":{\"type\":\"string\",\"value\":\"ADVANCED\"},"
      "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":false}}"));
    assert(strstr(out,
      "\"layout_settings\":{\"selected_layout\":{\"type\":\"string\",\"value\":\"CLASSIC\"},"
      "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}}"));
    free(out);
  }
  // Feature PARCIAL: a chave que falta e preenchida dentro da feature que ja
  // existia, depois da irma; o valor da irma e reescrito.
  {
    char *out = NULL;
    const char *parcial =
      "{\"version\":1,\"features\":{"
      "\"experience_settings\":{"
        "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":true}},"
      "\"layout_settings\":{"
        "\"selected_layout\":{\"type\":\"string\",\"value\":\"GRID\"}}}}";
    assert(ajustes_mesclar_blob(parcial, &out) > 0 && out);
    assert(strstr(out,
      "\"experience_settings\":{"
      "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":false},"
      "\"mode\":{\"type\":\"string\",\"value\":\"ADVANCED\"}}"));
    assert(strstr(out,
      "\"layout_settings\":{"
      "\"selected_layout\":{\"type\":\"string\",\"value\":\"CLASSIC\"},"
      "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}}"));
    free(out);
  }
  // features vazio: as duas features nascem sem virgula sobrando.
  {
    char *out = NULL;
    const char *vazio = "{\"version\":1,\"features\":{}}";
    assert(ajustes_mesclar_blob(vazio, &out) > 0 && out);
    assert(strstr(out,
      "\"features\":{\"experience_settings\":{\"mode\":{\"type\":\"string\",\"value\":\"ADVANCED\"},"
      "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":false}},"
      "\"layout_settings\":{\"selected_layout\":{\"type\":\"string\",\"value\":\"CLASSIC\"},"
      "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}}}"));
    free(out);
  }
  // Base SEM o proprio "features" — o "{}" que o sync semeia num pull vazio
  // (sync.c:1083-1092) e um {"version":1} sem objeto. O contrato oficial
  // popula as features suportadas de todo jeito (buildOutgoingBlob,
  // profileSettingsSyncServiceHelpers-05:97-119) e o normalizeBlob do web
  // aceita version ausente (profileSettingsSyncServiceHelpers-01-pull-rpc.js:145);
  // as chaves c_* do contrato nativo continuam por cima, sem versao inventada.
  {
    char *out = NULL;
    assert(ajustes_mesclar_blob("{}", &out) > 0 && out);
    assert(strstr(out,
      "\"features\":{\"experience_settings\":{\"mode\":{\"type\":\"string\",\"value\":\"ADVANCED\"},"
      "\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":false}},"
      "\"layout_settings\":{\"selected_layout\":{\"type\":\"string\",\"value\":\"CLASSIC\"},"
      "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}}}"));
    assert(strstr(out, "\"c_settings_v1\""));   // o contrato c_* de sempre
    free(out);
  }
  {
    char *out = NULL;
    assert(ajustes_mesclar_blob("{\"version\":1}", &out) > 0 && out);
    assert(strstr(out, "\"version\":1,\"features\":{\"experience_settings\":"));
    free(out);
  }

  // A caixa do que o servidor ja guarda: valor minusculo sobe minusculo.
  {
    char *out = NULL;
    const char *minuscula =
      "{\"version\":1,\"features\":{"
      "\"layout_settings\":{"
        "\"selected_layout\":{\"type\":\"string\",\"value\":\"modern\"},"
        "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":true}}}}";
    assert(ajustes_mesclar_blob(minuscula, &out) > 0 && out);
    assert(strstr(out, "\"value\":\"classic\""));
    free(out);
  }
  // Sem escolha nenhuma (perfil zerado): o export segue o padrao oficial do
  // layoutPreferences.js:10-22 — selected_layout MODERN com has_chosen_layout
  // false, e mode ausente porque nao ha modo.
  experiencia_perfil_carregar(0);
  {
    char *out = NULL;
    const char *vazio = "{\"version\":1,\"features\":{}}";
    assert(ajustes_mesclar_blob(vazio, &out) > 0 && out);
    assert(strstr(out,
      "\"layout_settings\":{\"selected_layout\":{\"type\":\"string\",\"value\":\"MODERN\"},"
      "\"has_chosen_layout\":{\"type\":\"boolean\",\"value\":false}}"));
    assert(strstr(out,
      "\"experience_settings\":{\"addon_setup_skipped\":{\"type\":\"boolean\",\"value\":false}}"));
    free(out);
  }

  // --- ADDON CONFIGURADO: DESLIGADO NAO CONTA (experienceModeRouting.js:13-20)
  // O setup so dispensa com URL configurada LIGADA (isAddonEnabled). A injecao
  // fica por ultimo: a API nao limpa a lista ("vazio nao substitui",
  // addons.c) e o resto da bateria precisa dela vazia.
  {
    AddonRemoto fake;
    memset(&fake, 0, sizeof fake);
    snprintf(fake.nome, sizeof fake.nome, "Addon de teste");
    snprintf(fake.url, sizeof fake.url, "https://exemplo.teste/manifest.json");
    fake.ativo = 0;   // configurado mas DESLIGADO
    assert(addons_definir_lista(&fake, 1) == 1 && addons_n() == 1);
  }
  experiencia_perfil_carregar(0);
  assert(experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 0, 0, 0, 0, 0, 0) == 1);
  assert(experiencia_rota() == EXP_ROTA_ADDONS);   // so desligado = setup
  {
    AddonRemoto ligado;
    memset(&ligado, 0, sizeof ligado);
    snprintf(ligado.nome, sizeof ligado.nome, "Addon de teste");
    snprintf(ligado.url, sizeof ligado.url, "https://exemplo.teste/manifest.json");
    ligado.ativo = 1;   // o mesmo addon, agora LIGADO
    assert(addons_definir_lista(&ligado, 1) == 1);
  }
  assert(experiencia_rota() == EXP_ROTA_HOME);

  printf("PASS app_experience perfil/rota/blob both features\n");
  return 0;
#endif
}
