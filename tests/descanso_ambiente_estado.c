// Checkpoint 31: a maquina de estados pura do MODO AMBIENTE. Sem GL, sem SDL,
// sem dados: prova que so a Vitrine entra, que a amostra/arte escolhem a fase
// e que o KEYUP marcado e consumido uma unica vez.
#define DESCANSO_SEM_GFX
#include "../src/descanso.c"
#include <assert.h>
#include <stdio.h>

int main(void) {
  // Desligado, ineligivel ou Legacy (Relogio/so escurecer): fora.
  assert(descanso_ambiente_fase(0, 1, ESM_ESTILO_VITRINE, 1, 1) == DESC_AMBIENTE_FORA);
  assert(descanso_ambiente_fase(1, 0, ESM_ESTILO_VITRINE, 1, 1) == DESC_AMBIENTE_FORA);
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_RELOGIO, 1, 1) == DESC_AMBIENTE_FORA);
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_ESCURECER, 1, 1) == DESC_AMBIENTE_FORA);

  // A ordem do fundo local: titulo > amostra > fundo gerado.
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_VITRINE, 1, 1) == DESC_AMBIENTE_TITULO);
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_VITRINE, 0, 1) == DESC_AMBIENTE_AMOSTRA);
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_VITRINE, 0, 0) == DESC_AMBIENTE_CARREGANDO);

  // Sem amostra local configurada, o modo ambiente continua sem preto.
  descanso_ambiente_dir(NULL);
  descanso_ambiente_dir("");
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_VITRINE, 0, 0) == DESC_AMBIENTE_CARREGANDO);
  // A amostra e o primeiro arquivo do pacote; a raiz e so guardada.
  descanso_ambiente_dir("deploy/app/art");
  assert(descanso_ambiente_fase(1, 1, ESM_ESTILO_VITRINE, 0, 1) == DESC_AMBIENTE_AMOSTRA);

  // O KEYUP da tecla que acordou e consumido uma vez.
  assert(descanso_engolir_keyup() == 0);
  descanso_ambiente_marcar_acordou();
  assert(descanso_engolir_keyup() == 1);
  assert(descanso_engolir_keyup() == 0);

#ifdef NV_TPK_NUVIO_HOME
  // Movimento ambiente (checkpoint 31): tabela oficial, transform linear de
  // 12950 ms com clamp, ease nos extremos e sorteio sem repetir o atual.
  {
    float m[6], m0[6], esc, dx, dy;
    int e, i;
    assert(descanso_ambient_movimentos() == 7);
    descanso_ambient_movimento(0, m);
    assert(m[0] == 1.00f && m[1] == 1.06f && m[2] == 0.0f && m[5] == 0.0f);
    descanso_ambient_movimento(5, m);
    assert(m[0] == 1.02f && m[1] == 1.08f && m[3] == -0.025f && m[5] == -0.020f);
    descanso_ambient_movimento(99, m);   // fora da tabela: nao toca em m
    assert(m[0] == 1.02f);
    descanso_ambient_movimento(2, m);    // pan horizontal +-2,5%
    descanso_ambient_transform(0.0f, m, &esc, &dx, &dy);
    assert(esc == 1.06f && dx == -0.025f && dy == 0.0f);
    descanso_ambient_transform(6475.0f, m, &esc, &dx, &dy);
    assert(esc == 1.06f && fabsf(dx) < 1e-6f);
    descanso_ambient_transform(12950.0f, m, &esc, &dx, &dy);
    assert(esc == 1.06f && fabsf(dx - 0.025f) < 1e-6f);
    descanso_ambient_transform(99999.0f, m, &esc, &dx, &dy);  // clamp no fim
    assert(fabsf(dx - 0.025f) < 1e-6f);
    descanso_ambient_transform(-100.0f, m, &esc, &dx, &dy);   // clamp no inicio
    assert(dx == -0.025f);
    // Cobertura: a margem da escala (em torno do centro) sempre supera o
    // deslocamento — nenhum movimento expoe borda fora da arte.
    for (e = 0; e < 7; e++) {
      int k;
      descanso_ambient_movimento(e, m0);
      for (k = 0; k <= 20; k++) {
        float adx, ady;
        descanso_ambient_transform((float)k * 647.5f, m0, &esc, &dx, &dy);
        adx = dx < 0.0f ? -dx : dx;
        ady = dy < 0.0f ? -dy : dy;
        assert(esc >= 1.0f);
        assert((esc - 1.0f) * 0.5f + 1e-6f >= adx);
        assert((esc - 1.0f) * 0.5f + 1e-6f >= ady);
      }
    }
    // ease cubic-bezier: extremos cravados e monotona nas amostras.
    assert(descanso_ambient_ease(0.0f) == 0.0f);
    assert(descanso_ambient_ease(1.0f) == 1.0f);
    { float prev = -1.0f;
      for (i = 0; i <= 10; i++) {
        float v = descanso_ambient_ease((float)i * 0.1f);
        assert(v >= prev && v >= 0.0f && v <= 1.0f);
        prev = v;
      } }
    // Sorteio: nunca o atual, sempre 0..6, deterministico pela semente.
    for (e = 0; e < 7; e++)
      for (i = 0; i < 50; i++) {
        int j = descanso_ambient_movimento_sortear(e, 12345u + (unsigned)i * 7919u + (unsigned)e);
        assert(j >= 0 && j < 7 && j != e);
      }
    assert(descanso_ambient_movimento_sortear(3, 4242u) ==
           descanso_ambient_movimento_sortear(3, 4242u));
    { int j = descanso_ambient_movimento_sortear(-1, 7u); assert(j >= 0 && j < 7); }
  }
  // Preload do proximo slide (gap A10): teto de 1 slide, so com a arte
  // corrente pronta, so depois da metade do slide, nunca fora do ambiente.
  assert(descanso_ambiente_preload_qtd(0) == 0);
  assert(descanso_ambiente_preload_qtd(1) == 0);
  assert(descanso_ambiente_preload_qtd(2) == DESC_AMBIENTE_PRELOAD_MAX);
  assert(descanso_ambiente_preload_qtd(30) == DESC_AMBIENTE_PRELOAD_MAX);
  assert(DESC_AMBIENTE_PRELOAD_MAX == 1);
  assert(descanso_ambiente_preload_deve(1, 1, 1, 5.0f, 10.0f) == 1);   // metade exata
  assert(descanso_ambiente_preload_deve(1, 1, 1, 4.9f, 10.0f) == 0);   // antes da metade
  assert(descanso_ambiente_preload_deve(1, 0, 1, 9.0f, 10.0f) == 0);   // sem arte corrente
  assert(descanso_ambiente_preload_deve(1, 1, 0, 9.0f, 10.0f) == 0);   // sem proximo
  assert(descanso_ambiente_preload_deve(0, 1, 1, 9.0f, 10.0f) == 0);   // fora do ambiente
  assert(descanso_ambiente_preload_deve(1, 1, 1, 9.0f, 0.0f) == 0);    // janela invalida
  puts("descanso ambiente estado: preload do proximo slide ok");
  puts("descanso ambiente estado: movimento ambiente ok");
#endif

  puts("descanso ambiente estado: fases e wake key-up ok");
  return 0;
}
