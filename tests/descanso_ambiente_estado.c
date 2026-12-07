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

  puts("descanso ambiente estado: fases e wake key-up ok");
  return 0;
}
