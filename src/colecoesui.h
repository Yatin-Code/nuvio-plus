#ifndef NV_COLECOESUI_H
#define NV_COLECOESUI_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
int colecoesui_iniciar(void);
void colecoesui_evento(const SDL_Event *e);
void colecoesui_desenhar(Uint32 agora);
int colecoesui_quer_sair(void);
int colecoesui_grupos_n(void);
int colecoesui_foco(void);
int colecoesui_modo_pastas(void);
int colecoesui_pastas_n(void);
int colecoesui_foco_pasta(void);
int colecoesui_editando(void);
int colecoesui_acao(void);
float colecoesui_scroll(void);
#endif
#endif
