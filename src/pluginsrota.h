#ifndef NV_PLUGINSROTA_H
#define NV_PLUGINSROTA_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
// Rota oficial `plugins` (checkpoint 29, P1-P16 do audit de 2026-12-09):
// pluginsScreen.js + methods 01/02/04 sobre o backend plugins.c que ja
// existia. So existe com a flag; sem ela, pluginsui.c segue a lista Glass.
int  pluginsrota_abrir(void);
void pluginsrota_evento(const SDL_Event *e);
void pluginsrota_atualizar(float dt, Uint32 agora);
void pluginsrota_desenhar(Uint32 agora);
int  pluginsrota_quer_sair(void);
// Parada focada achatada: 0 Adicionar, 1 global, 2 agrupar, depois por
// repositorio o cabecalho e (se expandido) os provedores. Acesso so leitura
// para testes e para o desenho compartilhar o mesmo calculo.
int  pluginsrota_foco(void);
int  pluginsrota_paradas(void);
int  pluginsrota_expandido(void);   // repo expandido, -1 = nenhum
int  pluginsrota_acao(void);       // acao do cabecalho focado (Left/Right)
int  pluginsrota_confirmando(void); // 0 nao, 1 remover repo (foco comeca em Nao)
int  pluginsrota_confirmar_foco(void);
int  pluginsrota_diag_foco(void);  // 1 quando o diagnostico do provedor focado esta aberto
int  pluginsrota_teste_rodando(void);    // 1 enquanto o teste por provedor corre
int  pluginsrota_teste_diag_foco(void);  // 1 quando o diagnostico do teste focado esta aberto
int  pluginsrota_teste_estado(void);     // estado do teste em cena no focado (-99 nenhum)
const char *pluginsrota_status(void);
int  pluginsrota_status_classe(void); // 0 nenhum, 1 sucesso, 2 erro
int  pluginsrota_pediu_relogio(void);
int  pluginsrota_runtime(void);    // 0 pronto, 1 limitado, 2 nao suportado
const char *pluginsrota_tipo_repo(const char *tipo);
#endif
#endif
