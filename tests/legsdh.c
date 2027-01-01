// O FILTRO SDH (src/legsdh.c) contra a semantica do subtitleSdhFilter.js do
// web: colchetes, >>, rotulos de falante, parenteses (sem trocar o (1) de
// numero), desenhos do ASS preservados, linhas vazias colapsadas, e o reescrito
// do arquivo ASS inteiro (so o campo Text de cada Dialogue). Sem rede.
#include "../src/legsdh.c"
#include <assert.h>

static int falhas;
static void igual(const char *entrada, const char *esperado, const char *oque) {
  char *r = legsdh_texto(entrada);
  int ok = !strcmp(r, esperado);
  printf("  %-58s %s\n", oque, ok ? "ok" : "FALHOU");
  if (!ok) { falhas++; printf("      obtido: [%s]\n      esperado: [%s]\n", r, esperado); }
  free(r);
}

static void igualAss(const char *entrada, const char *esperado, const char *oque) {
  char *r = legsdh_ass(entrada);
  int ok = !strcmp(r, esperado);
  printf("  %-58s %s\n", oque, ok ? "ok" : "FALHOU");
  if (!ok) { falhas++; printf("      obtido: [%s]\n      esperado: [%s]\n", r, esperado); }
  free(r);
}

int main(void) {
  printf("-- legsdh (marcas de surdos fora da legenda)\n");

  /* colchetes e >> */
  igual("[music playing]\nHello there.\n", "Hello there.",
        "colchete de musica sai, a fala fica (sem vizinhas: sem \\n)");
  igual(">> Narrator speaking now.\n", "Narrator speaking now.",
        "o >> de narrador sai");

  /* rotulo de falante */
  igual("JOHN: How are you?\n", "How are you?", "rotulo em maiusculas sai");
  // A regra do web e agressiva de proposito: rotulo curto capitalizado com
  // dois-pontos e texto na frente e falante, mesmo com minusculas no meio.
  igual("John: How are you?\n", "How are you?",
        "rotulo curto capitalizado sai mesmo com minusculas no meio");
  igual("- MARIA: Fine, thanks.\n", "- Fine, thanks.",
        "o traco do dialogo fica, o rotulo sai");
  igual("[JOHN]: Hello!\n", "Hello!", "rotulo entre colchetes sai");

  /* rotulo sem texto na frente nao sai (fim do cue) */
  // Sem minuscula o rotulo e falante mesmo sem texto depois (o web testa a
  // regra da minuscula ANTES do texto-na-frente).
  igual("JOHN:\n", "", "rotulo todo em maiusculas sai mesmo sem texto depois");

  /* parenteses */
  igual("(door slams)\nHi.\n", "Hi.", "parentesis de efeito sai");
  igual("The answer is (1) here.\n", "The answer is (1) here.",
        "parentesis so de numero fica");
  igual("She said (softly) hello.\n", "She said hello.",
        "parentesis de modo sai (espacos vao junto)");

  /* tags ficam e o texto nelas tambem */
  igual("<i>[applause]</i>\n<b>Hello</b>.\n", "<i></i><b>Hello</b>.",
        "tags HTML ficam, o conteudo removido sai");

  /* linha que so tinha marca colapsa; o \\n entre falas mantem a estrutura */
  igual("[music]\n\nFirst line.\n[music]\nSecond line.\n",
        "First line.\nSecond line.",
        "linhas vazias somem; o \\n entre falas vivas fica");
  igual("[music]\n", "", "cue que so tinha marca fica vazio");
  igual("[music][applause]\n-\n-\n", "", "so marcas e tracos: vazio");

  /* o ASS: so o campo Text de cada Dialogue */
  igualAss(
    "[Script Info]\nTitle: Teste\n\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: 0,0:00:01.00,0:00:02.00,Default,JOHN,0,0,0,,[music] Hello there.\n"
    "Dialogue: 0,0:00:02.00,0:00:03.00,Default,,0,0,0,,(door) Second line.\n",
    "[Script Info]\nTitle: Teste\n\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: 0,0:00:01.00,0:00:02.00,Default,JOHN,0,0,0,,Hello there.\n"
    "Dialogue: 0,0:00:02.00,0:00:03.00,Default,,0,0,0,,Second line.\n",
    "ASS: so o campo Text e filtrado");

  igualAss(
    "[Events]\nFormat: Marked, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: Marked=0,0:00:01.00,0:00:02.00,Default,,0,0,0,,[SIREN] Go!\n",
    "[Events]\nFormat: Marked, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: Marked=0,0:00:01.00,0:00:02.00,Default,,0,0,0,,Go!\n",
    "ASS: o formato Marked= infere o campo Text");

  igualAss(
    "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,{\\p1}m 10 10 l 20 20{\\p0}\n",
    "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,{\\p1}m 10 10 l 20 20{\\p0}\n",
    "ASS: o desenho (\\p) fica intacto");

  // O web so toca em Dialogue DENTRO de [Events]; fora, a linha fica.
  igualAss(
    "sem cabecalho nenhum\nDialogue: 0:00:01.00,0:00:02.00,,[bell] Ola.\n",
    "sem cabecalho nenhum\nDialogue: 0:00:01.00,0:00:02.00,,[bell] Ola.\n",
    "ASS: Dialogue fora de [Events] nao e tocado");

  if (falhas) { printf("legsdh: %d FALHAS\n", falhas); return 1; }
  puts("legsdh: ok");
  return 0;
}
