// FILTRO SDH (subtitleSdhFilter.js do web): remove as marcas de legenda para
// surdos — [musica], >>, rotulos de falante em maiusculas, (telefone) — sem
// tocar nas tags de estilo nem nos desenhos do ASS. Duas entradas:
//   legsdh_texto  — o TEXTO de um cue (modo plain, tags HTML do SRT/WebVTT);
//   legsdh_ass    — o ARQUIVO ASS inteiro (so o campo Text de cada Dialogue).
// O interruptor mora nos Ajustes (legSdhLocal); o padrao do web e OFF.
#ifndef NV_LEGSDH_H
#define NV_LEGSDH_H

/* Ambos devolvem um buffer malloc (dono = quem chamou) e nunca NULL com
 * `entrada` nao nula: sem nada a remover, o conteudo sai igual. */
char *legsdh_texto(const char *entrada);
char *legsdh_ass(const char *entrada);
#endif
