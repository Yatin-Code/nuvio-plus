// AS REGRAS DE REVERTER DO SIMKL (T142/T243/S260): os seis grupos do
// simklRewatchMode.test.mjs — o limiar (min_progress com override dos
// creditos), as portas do stop e da marcar, a pergunta do semi-automatico
// (48 h), o resultado do /sync/history e a consulta do scrobble.
//
//   bash tests/simklrever.sh
#include "../src/simklrever.h"
#include "../src/js.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  // --- O PLANO MANDA (isSimklRewatchPlanEligible) ----------------------------
  assert(simklrever_plano_elegivel("pro") && simklrever_plano_elegivel("VIP"));
  assert(simklrever_plano_elegivel("Vip"));
  assert(!simklrever_plano_elegivel("free") && !simklrever_plano_elegivel(""));
  assert(!simklrever_plano_elegivel(NULL));

  // --- O LIMIAR (resolvedSimklCompletionPercent + simklMinProgressPercent) ---
  // O do usuario vale quando ele mesmo ja e 80+; abaixo disso, o piso 80.
  assert(simklrever_fim_percentual(80, -1) == 80);
  assert(simklrever_fim_percentual(95, -1) == 95);
  assert(simklrever_fim_percentual(60, -1) == 80);    // usuario baixo: piso
  // O fim REAL do conteudo (creditos) entra quando chega a 80+ e passa o do
  // usuario; abaixo de 80 nao rebaixa o limiar.
  assert(simklrever_fim_percentual(80, 97) == 97);
  assert(simklrever_fim_percentual(90, 85) == 90);
  assert(simklrever_fim_percentual(80, 70) == 80);
  // O min_progress do pedido: truncado, preso em 50..100.
  assert(simklrever_min_progress(80) == 80);
  assert(simklrever_min_progress(97) == 97);
  assert(simklrever_min_progress(30) == 50);
  assert(simklrever_min_progress(150) == 100);

  // --- A CONSULTA DO SCROBBLE (simklScrobbleQuery) ---------------------------
  { char q[64];
    simklrever_consulta_scrobble(85, 0, q, sizeof q);
    assert(!strcmp(q, "min_progress=85"));
    simklrever_consulta_scrobble(85, 1, q, sizeof q);
    assert(!strcmp(q, "min_progress=85&allow_rewatch=yes")); }

  // --- O STOP (shouldRecordSimklRewatchOnStop) -------------------------------
  // Modo desligado ou plano fora: nunca.
  assert(!simklrever_gravar_no_stop(SR_OFF, "pro", 1, 95.0, 80, 1, 0, 0));
  assert(!simklrever_gravar_no_stop(SR_AUTOMATICO, "free", 1, 95.0, 80, 1, 0, 0));
  // Nao e stop, sem prova de reproducao ou abaixo do limiar: nao.
  assert(!simklrever_gravar_no_stop(SR_AUTOMATICO, "pro", 0, 95.0, 80, 1, 0, 0));
  assert(!simklrever_gravar_no_stop(SR_AUTOMATICO, "pro", 1, 95.0, 80, 0, 0, 0));
  assert(!simklrever_gravar_no_stop(SR_AUTOMATICO, "pro", 1, 79.9, 80, 1, 0, 0));
  // Automatico: grava direto.
  assert(simklrever_gravar_no_stop(SR_AUTOMATICO, "pro", 1, 80.0, 80, 1, 0, 0));
  // Semi-automatico: so com sessao de rewatch rodando OU o sim do prompt.
  assert(!simklrever_gravar_no_stop(SR_SEMI_AUTOMATICO, "pro", 1, 95.0, 80, 1, 0, 0));
  assert(simklrever_gravar_no_stop(SR_SEMI_AUTOMATICO, "pro", 1, 95.0, 80, 1, 1, 0));
  assert(simklrever_gravar_no_stop(SR_SEMI_AUTOMATICO, "pro", 1, 95.0, 80, 1, 0, 1));

  // --- A MARCAR (shouldRecordSimklRewatchOnMark) -----------------------------
  assert(!simklrever_gravar_na_marca(SR_OFF, "pro", 1, 0));
  assert(!simklrever_gravar_na_marca(SR_AUTOMATICO, "free", 1, 0));
  assert(!simklrever_gravar_na_marca(SR_AUTOMATICO, "pro", 0, 0));  // nem repetida nem explicita
  assert(simklrever_gravar_na_marca(SR_AUTOMATICO, "pro", 1, 0));   // repetida
  assert(simklrever_gravar_na_marca(SR_SEMI_AUTOMATICO, "vip", 0, 1)); // explicita

  // --- A PERGUNTA (shouldAskToStartSimklRewatch) -----------------------------
  { long long agora = 1000000000000LL;
    assert(!simklrever_deve_perguntar(SR_OFF, "pro", 50.0, 80, 1, 0, agora));
    assert(!simklrever_deve_perguntar(SR_AUTOMATICO, "pro", 50.0, 80, 1, 0, agora));
    assert(!simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "free", 50.0, 80, 1, 0, agora));
    // A barra: no fim do video (acima do limiar) a pergunta nao vem.
    assert(!simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "pro", 90.0, 80, 1, 0, agora));
    // Nunca vista: nao pergunta.
    assert(!simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "pro", 50.0, 80, 0, 0, agora));
    // Ja vista sem hora da marca: pergunta.
    assert(simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "pro", 50.0, 80, 1, 0, agora));
    // Vista ha menos de 48 h: nao; ha 48 h ou mais: sim.
    assert(!simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "pro", 50.0, 80, 1,
                                      agora - SR_INTERVALO_MS + 1, agora));
    assert(simklrever_deve_perguntar(SR_SEMI_AUTOMATICO, "pro", 50.0, 80, 1,
                                     agora - SR_INTERVALO_MS, agora)); }

  // --- O RESULTADO DO /sync/history (simklRewatchOutcome) --------------------
  assert(simklrever_resultado(2, "active") == 1);      // gravado
  assert(simklrever_resultado(1, "completed") == 1);
  assert(simklrever_resultado(1, "CLOSED") == 1);
  assert(simklrever_resultado(0, "active") == 0);      // eco sem episodio: nao
  assert(simklrever_resultado(0, "too_soon") == 2);    // cedo demais
  assert(simklrever_resultado(3, "too_soon") == 2);    // cedo vence o eco
  assert(simklrever_resultado(0, "") == 0);
  assert(simklrever_resultado(0, NULL) == 0);

  // --- AS CORRIDAS (T243: deriveSimklRewatchRuns) ----------------------------
  { SimklReverRun runs[4];
    const char *shows =
      "{\"shows\":["
      // Serie A: sessao ativa com S1E5 e S1E6 vistos — a corrida para em S1E6.
      "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
      "\"last_watched_at\":\"2024-01-06T10:00:00Z\","
      "\"show\":{\"title\":\"Serie A\",\"ids\":{\"imdb\":\"tt0000001\",\"tmdb\":11}},"
      "\"seasons\":[{\"number\":1,\"episodes\":["
      "{\"number\":5,\"watched_at\":\"2024-01-05T10:00:00Z\"},"
      "{\"number\":6,\"watched_at\":\"2024-01-06T10:00:00Z\"}]}]},"
      // Sessao TERMINADA (closed): nao vira corrida.
      "{\"is_rewatch\":true,\"rewatch_status\":\"closed\","
      "\"show\":{\"title\":\"Serie B\",\"ids\":{\"imdb\":\"tt0000002\"}},"
      "\"seasons\":[{\"number\":1,\"episodes\":[{\"number\":2,"
      "\"watched_at\":\"2024-02-01T10:00:00Z\"}]}]},"
      // Serie C: ativa, mas SEM episodio com watched_at: nada deriva.
      "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
      "\"show\":{\"title\":\"Serie C\",\"ids\":{\"imdb\":\"tt0000003\"}},"
      "\"seasons\":[]}"
      "]}";
    int n = simklrever_derivar(shows, NULL, runs, 4);
    assert(n == 1);
    assert(!strcmp(runs[0].conteudo, "tt0000001"));
    assert(runs[0].temporada == 1 && runs[0].episodio == 6);
    assert(runs[0].marcadoMs == (long long)js_ms_iso("2024-01-06T10:00:00Z"));
    // As chaves de casamento: o canonico + os ids da obra.
    assert(simklrever_run_de(runs, n, "tt0000001", NULL) == 1);
    assert(simklrever_run_de(runs, n, "tmdb:11", NULL) == 1);
    assert(simklrever_run_de(runs, n, "tt0000002", NULL) == 0);
    assert(simklrever_run_de(runs, n, "", NULL) == 0);
    // Duas sessoes ativas da MESMA obra: a marca mais recente manda, e o
    // grupo e um so.
    { const char *duas =
        "{\"shows\":["
        "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
        "\"show\":{\"ids\":{\"imdb\":\"tt0000001\"}},"
        "\"seasons\":[{\"number\":2,\"episodes\":[{\"number\":4,"
        "\"watched_at\":\"2024-03-01T10:00:00Z\"}]}]},"
        "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
        "\"show\":{\"ids\":{\"imdb\":\"tt0000001\"}},"
        "\"seasons\":[{\"number\":2,\"episodes\":[{\"number\":7,"
        "\"watched_at\":\"2024-03-02T10:00:00Z\"}]}]}]}";
      n = simklrever_derivar(duas, NULL, runs, 4);
      assert(n == 1);
      assert(runs[0].temporada == 2 && runs[0].episodio == 7);
      assert(runs[0].marcadoMs == (long long)js_ms_iso("2024-03-02T10:00:00Z")); }
    // Anime com ids do MAL: o canonico e mal:... (a preferencia daqui).
    { const char *anime =
        "{\"anime\":[{\"is_rewatch\":true,\"rewatch_status\":\"active\","
        "\"anime\":{\"title\":\"Frieren\",\"ids\":{\"mal\":52991,\"imdb\":\"tt22248376\"}},"
        "\"seasons\":[{\"number\":1,\"episodes\":[{\"number\":3,"
        "\"watched_at\":\"2024-04-01T10:00:00Z\"}]}]}]}";
      n = simklrever_derivar(NULL, anime, runs, 4);
      assert(n == 1);
      assert(!strcmp(runs[0].conteudo, "mal:52991"));
      assert(runs[0].temporada == 1 && runs[0].episodio == 3);
      // E casa pelo imdb tambem (as chaves).
      assert(simklrever_run_de(runs, n, "tt22248376", NULL) == 1); }
    // A ORDEN: a marca mais recente primeiro.
    { const char *duas =
        "{\"shows\":["
        "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
        "\"show\":{\"ids\":{\"imdb\":\"tt0000001\"}},"
        "\"seasons\":[{\"number\":1,\"episodes\":[{\"number\":2,"
        "\"watched_at\":\"2024-01-01T10:00:00Z\"}]}]},"
        "{\"is_rewatch\":true,\"rewatch_status\":\"active\","
        "\"show\":{\"ids\":{\"imdb\":\"tt0000002\"}},"
        "\"seasons\":[{\"number\":1,\"episodes\":[{\"number\":2,"
        "\"watched_at\":\"2024-05-01T10:00:00Z\"}]}]}]}";
      n = simklrever_derivar(duas, NULL, runs, 4);
      assert(n == 2);
      assert(!strcmp(runs[0].conteudo, "tt0000002"));
      assert(!strcmp(runs[1].conteudo, "tt0000001")); }
    // Sem corridas (modo desligado e as listas vazias do app): zero.
    assert(simklrever_derivar(NULL, NULL, runs, 4) == 0);
    assert(simklrever_derivar("{}", "{}", runs, 4) == 0); }

  puts("simklrever: ok");
  return 0;
}
