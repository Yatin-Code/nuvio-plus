// AS REGRAS DE REVERTER DO SIMKL (T142/T243/S260): os seis grupos do
// simklRewatchMode.test.mjs — o limiar (min_progress com override dos
// creditos), as portas do stop e da marcar, a pergunta do semi-automatico
// (48 h), o resultado do /sync/history e a consulta do scrobble.
//
//   bash tests/simklrever.sh
#include "../src/simklrever.h"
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

  puts("simklrever: ok");
  return 0;
}
