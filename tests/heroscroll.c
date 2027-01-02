// A ROLAGEM DA SINOPSE DO DESTAQUE (T248/T249): o plano do web
// (buildHeroDescriptionScrollPlan — overflow-only, duracao por linha) e a
// maquina de fases (espera, rola, pausa no fim, volta, tres ciclos; pausa
// congela, retomar volta ao topo). Os dois testes do oficial em um so lugar.
//
//   bash tests/heroscroll.sh
#include "../src/heroscroll.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  HeroRolaPlano p;
  HeroRolaEstado e;

  // --- O PLANO (T248: homeDescriptionAutoScrollRaf) --------------------------
  // Sem estouro: nada para rolar (o web recusa distancia <= 1).
  assert(heroscroll_plano(100.0f, 100.0f, 30.0f, &p) == 0);
  assert(heroscroll_plano(101.0f, 100.0f, 30.0f, &p) == 0);   // 1 px: tambem nao
  // Entradas sem sentido: nulo.
  assert(heroscroll_plano(0.0f, 100.0f, 30.0f, &p) == 0);
  assert(heroscroll_plano(300.0f, 100.0f, 0.0f, &p) == 0);
  // Estouro de 3 linhas: distancia 90, duracao 3 x 2500 ms, tres ciclos.
  assert(heroscroll_plano(190.0f, 100.0f, 30.0f, &p) == 1);
  assert(p.distancia == 90.0f);
  assert(p.duracaoMs == 7500);
  assert(p.ciclos == 3);
  assert((int)(p.fadePx * 100) == (int)(100.0f * 0.18f * 100));  // 18% da caixa

  // --- AS FASES (T249: homeDescriptionAutoScrollTimers) ----------------------
  heroscroll_plano(190.0f, 100.0f, 30.0f, &p);
  heroscroll_inicia(&e, &p, 1000);
  assert(e.fase == HS_ESPERA && e.ciclo == 0);
  // A espera de 6 s fica no topo.
  assert(heroscroll_offset(&e, 1000 + 5999) == 0.0f);
  assert(e.fase == HS_ESPERA);
  assert(heroscroll_offset(&e, 1000 + 6000) == 0.0f);
  assert(e.fase == HS_ROLA);
  // O ritmo e LINEAR na duracao (o web: distancia * progresso).
  assert((int)(heroscroll_offset(&e, 1000 + 6000 + 3750) * 100) == 4500);
  // O fim chega: pausa de 4 s com o texto todo subido.
  assert(heroscroll_offset(&e, 1000 + 6000 + 7500) == 90.0f);
  assert(e.fase == HS_FIM);
  assert(heroscroll_offset(&e, 1000 + 6000 + 7500 + 4000) == 90.0f);
  assert(e.fase == HS_VOLTA);
  // A volta e de 600 ms.
  assert((int)(heroscroll_offset(&e, 1000 + 6000 + 7500 + 4000 + 300) * 100) == 4500);
  assert(heroscroll_offset(&e, 1000 + 6000 + 7500 + 4000 + 600) == 0.0f);
  assert(e.fase == HS_ESPERA && e.ciclo == 1);

  // --- TRES CICLOS E PARA ----------------------------------------------------
  { unsigned t = 1000, i;
    heroscroll_inicia(&e, &p, t);
    for (i = 0; i < 3; i++) {                    // espera + rola + fim + volta
      t += HS_ESPERA_MS + (unsigned)p.duracaoMs + HS_FIM_MS + HS_VOLTA_MS;
      heroscroll_offset(&e, t);
    }
    assert(e.ciclo == 3 && e.fase == HS_PARADA);
    // Parado, o offset fica 0 para sempre.
    assert(heroscroll_offset(&e, t + 60000) == 0.0f);
  }

  // --- A PAUSA CONGELA E O RETOMAR VOLTA AO TOPO -----------------------------
  heroscroll_inicia(&e, &p, 1000);
  heroscroll_offset(&e, 1000 + HS_ESPERA_MS + 1000);   // ja rolou um pedaco
  heroscroll_pausa(&e, 1000 + HS_ESPERA_MS + 1000);
  { float congelado = heroscroll_offset(&e, 1000 + HS_ESPERA_MS + 5000);
    assert(congelado > 0.0f);
    assert(heroscroll_offset(&e, 1000 + HS_ESPERA_MS + 5000) == congelado); }
  // O retomar do web: topo, ciclo 0, espera de novo.
  heroscroll_retoma(&e, 20000);
  assert(e.fase == HS_ESPERA && e.ciclo == 0 && e.pausado == 0);
  assert(heroscroll_offset(&e, 20000 + HS_ESPERA_MS - 1) == 0.0f);

  // --- PARA DE VEZ -----------------------------------------------------------
  heroscroll_para(&e);
  assert(heroscroll_offset(&e, 999999) == 0.0f);
  // Pausar/retomar num estado parado nao revivem nada.
  heroscroll_pausa(&e, 100);
  heroscroll_retoma(&e, 200);
  assert(e.fase == HS_PARADA);

  puts("heroscroll: ok");
  return 0;
}
