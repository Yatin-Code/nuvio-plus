#ifndef NV_COLECOESUI_H
#define NV_COLECOESUI_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
int colecoesui_iniciar(void);
void colecoesui_evento(const SDL_Event *e);
void colecoesui_desenhar(Uint32 agora);
int colecoesui_quer_sair(void);
int colecoesui_grupos_n(void);
int colecoesui_foco(void);              // -1 quando o foco esta em "+ New Collection"
int colecoesui_foco_novo(void);         // 1 = foco no botao New
int colecoesui_reordenando(void);       // 1 = sessao de reorder aberta
int colecoesui_apagando(void);          // 1 = dialogo de apacao aberto
int colecoesui_modo_pastas(void);
int colecoesui_pastas_n(void);
int colecoesui_foco_pasta(void);
int colecoesui_editando(void);
int colecoesui_editor_foco(void);      // indice sequencial no formulario do editor (#25)
int colecoesui_editor_dialogo(void);   // 0 nenhum, 1 nao-salvo, 2 apagar pasta
int colecoesui_editor_pastas(void);    // pastas do draft do editor
int colecoesui_editor_salvavel(void);  // titulo + ao menos uma pasta (canSaveCollectionDraft)
int colecoesui_editor_subvista(void);   // 0 editor, 1 pasta, 2 catalogo, 3 genero, 4 emoji, 5 tmdb, 6 trakt (#25)
int colecoesui_editor_pasta_foco(void); // indice sequencial no sub-editor de pasta
int colecoesui_editor_pasta_fontes(void);// fontes do draft da pasta em edicao
int colecoesui_acao(void);
float colecoesui_scroll(void);
#endif
#endif
