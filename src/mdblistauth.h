// Vinculo MDBList por perfil: OAuth 2.0 de dispositivo, tokens e renovacao.
// Espelha o mdbListAccount.js do app web: /oauth/device-authorization/ inicia,
// /oauth/token/ pergunta (device_code e refresh_token) e revoga, /user da a
// conta. O transporte de tracking (leitura de assistidos, scrobble) e a cena
// de ajustes consomem este cabecalho.
#ifndef NV_MDBLISTAUTH_H
#define NV_MDBLISTAUTH_H
#include <stdint.h>

typedef struct { unsigned geracao; int perfil; uint64_t sessao; } MbaEscopo;

/* Capture once per sync; all requests must keep this scope. */
int mdblistauth_escopo(MbaEscopo *out);
int mdblistauth_token_escopo(const MbaEscopo *scope, char *out, unsigned size);
int mdblistauth_escopo_atual(const MbaEscopo *scope);
int mdblistauth_renovar_escopo(const MbaEscopo *scope);
/* Wait for auth only after releasing the session guard; on success caller must unlock.
   No auth/session calls while held. Name belongs to the guarded owner. */
int mdblistauth_escopo_travar(const MbaEscopo *scope, char *nome, unsigned tam);
void mdblistauth_escopo_destravar(void);
/* Only while mdblistauth_escopo_travar succeeded. */
long mdblistauth_usuario_id_travado(void);
const char *mdblistauth_vinculo_travado(void);

typedef enum {
  MBA_PARADO = 0,
  MBA_PEDINDO,     // buscando o codigo do dispositivo
  MBA_AGUARDANDO,  // codigo na tela, esperando a pessoa autorizar
  MBA_LIGADO,      // token obtido e guardado
  MBA_ERRO,
  MBA_INVALIDO     // refresh recusado: so vinculando de novo
} MbaEstado;

void mdblistauth_comecar(void);
void mdblistauth_passo(unsigned agoraMs);
void mdblistauth_renovar_agora(void);   // 401 da API: renovacao imediata
MbaEstado   mdblistauth_estado(void);
const char *mdblistauth_codigo(void);   // user_code para a pessoa digitar
const char *mdblistauth_url(void);      // verification_uri validada
const char *mdblistauth_erro(void);
int mdblistauth_aguardando(void);
void mdblistauth_cancelar(void);
int  mdblistauth_configurado(void);     // o pacote tem a chave do aplicativo
int  mdblistauth_ligado(void);          // token valido em memoria
const char *mdblistauth_token(void);    // access token em vigor, "" se nao
long mdblistauth_usuario_id(void);
const char *mdblistauth_usuario_nome(void);
int  mdblistauth_carregar(void);
int  mdblistauth_carregar_perfil(int perfil);
int  mdblistauth_trocar_perfil(int perfil);
int  mdblistauth_perfil(void);
void mdblistauth_esquecer(void);        // logout: apaga todos os perfis
void mdblistauth_desconectar(void);     // apaga este perfil e revoga
int  mdblistauth_desconectado(void);

/* Nome de arquivo do dono atual: "mdblist-v2-<hex do dono|anon><meio>-p<perfil>.txt".
   `meio` e "" (credencial), "-fluxo" ou "-retrato"; trava propria por dentro. */
void mdblistauth_arquivo(char *dst, unsigned tam, int perfil, const char *meio);

#endif
