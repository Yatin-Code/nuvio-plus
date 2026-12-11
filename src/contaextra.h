#ifndef NV_CONTAEXTRA_H
#define NV_CONTAEXTRA_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
// Checkpoint 08 (serverConnection) + 09 (syncCode), so com a flag.
// Logica pura espelhando serverDiscovery.js/serverConfiguration.js e a
// tela syncCodeScreen.js; a UI e um estado aberto sobre o login.
enum {
  CONTA_OK = 0, CONTA_ERRO_URL, CONTA_ERRO_OFICIAL, CONTA_ERRO_CONEXAO,
  CONTA_ERRO_HTTP, CONTA_ERRO_GRANDE, CONTA_ERRO_DOC, CONTA_ERRO_VERSAO,
  CONTA_ERRO_SERVICO, CONTA_ERRO_NAOSELF, CONTA_ERRO_CONFIG, CONTA_ERRO_AUTH
};
#define CONTA_DOC_MAX (64 * 1024)
typedef struct {
  char backend[300], chave[1200], descoberta[600];
  int capEmail, capTv, capParty;
} ContaServidor;

int contaextra_url_valida(const char *s);
int contaextra_url_descoberta(const char *entrada, char *dst, unsigned tam);
int contaextra_privado(const char *hostOuUrl);
int contaextra_seguro(const char *url);
int contaextra_publico(const char *url);
int contaextra_mesmo(const char *a, const char *b);
int contaextra_analisar(const char *doc, const char *urlDescoberta, ContaServidor *out);
const char *contaextra_erro_texto(int erro, int status);

void contaextra_carregar(void);
int  contaextra_personalizado(void);
const ContaServidor *contaextra_atual(void);
void contaextra_aplicar_salvo(void);              // arranque: reaplica o custom salvo
void contaextra_aplicar(const ContaServidor *cfg); // persiste + nuvem + sessao_sair
void contaextra_usar_oficial(void);                // limpa + restaura padrao + sessao_sair

void contaextra_descobrir(const char *entrada);
int  contaextra_descobrindo(void);
int  contaextra_resultado(ContaServidor *out, int *erro); // 0 pendente, 1 ok, -1 erro
void contaextra_cancelar_descoberta(void);

// syncCode (09): LocalStore "manualSyncCode" do oficial, aqui dados_dir.
void syncode_carregar(void);
const char *syncode_codigo(void);
void syncode_definir(const char *codigo);
void syncode_limpar(void);

// UI sobre a tela de login. tela: 0 servidor, 1 codigo de sincronia.
int  contaextra_abrir(int tela);
int  contaextra_aberto(void);
int  contaextra_tela(void);
int  contaextra_modo(void);   // 0 lista, 1 entrada, 2 revisao, 3 oficial, 4 codigo(dialogo)
int  contaextra_foco(void);
void contaextra_ir_oficial(void);   // abre direto na revisao do servidor oficial
void contaextra_evento(const SDL_Event *e);
void contaextra_atualizar(float dt, Uint32 agora);
void contaextra_desenhar(Uint32 agora);

// Lista do servidor (auth-simple-*): actions min(920px, largura util com o
// padding de 72px da shell), pilha hero+cartoes centrada na tela.
float contaextra_lista_largura(float telaW);
float contaextra_lista_altura(int nCartoes);
float contaextra_lista_topo(float telaH, int nCartoes);

// Tela do codigo de sincronia (syncCodeScreen.js): o mesmo auth-simple-shell
// com UM subtitulo no hero — altura/topo proprios, mesma largura de 920px.
float contaextra_sync_altura(void);
float contaextra_sync_topo(float telaH);

// Dialogos do servidor (settings-text-dialog): largura min(720, vw-96),
// padding 48, gap 32 entre os filhos; as alturas somam titulo 48, mensagem
// (margem 12), cartoes de 78 / aviso e botoes de 80 medidos.
float contaextra_dialogo_largura(float telaW);
float contaextra_dialogo_altura_entrada(float msgH, float erroH);
float contaextra_dialogo_altura_revisao(float msgH, float avisoH);
float contaextra_dialogo_altura_oficial(float msgH);
float contaextra_dialogo_altura_sync(void);
#endif
#endif
