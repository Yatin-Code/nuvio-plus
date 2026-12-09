#ifndef NV_AMBIENTCFG_H
#define NV_AMBIENTCFG_H
#define AMBIENTCFG_KEYS_MAX 3
#define AMBIENTCFG_KEY_MAX 96
#ifdef NV_TPK_NUVIO_HOME
// Configuracao oficial do Modo Ambiente (checkpoint 31, A1-A5):
// ambientModeStore.js — enabled (padrao true, separado do timeout),
// timeoutMinutes em [1,2,5,10,15,30] (padrao 5), catalogKeys com no maximo
// 3 chaves. Persistida por perfil em dados_dir ("ambient-p<perfil>.txt").
// As chaves guardadas sao as origens nativas dos itens (CatItem.origem, o id
// do manifesto do addon): e a granularidade que o catalogo nativo expoe ao
// descanso.selecionar_origens; a chave oficial e por catalogo da Home.
void ambientcfg_carregar(void);          // uma vez; idempotente
int  ambientcfg_habilitado(void);
void ambientcfg_definir_habilitado(int ligado);
int  ambientcfg_timeout_min(void);
void ambientcfg_definir_timeout_min(int minutos);  // normaliza para as opcoes
int  ambientcfg_opcoes_n(void);
int  ambientcfg_opcao(int i);            // minutos da opcao i (0..5)
int  ambientcfg_indice_opcao(int minutos);
int  ambientcfg_catalogos_n(void);
const char *ambientcfg_catalogo(int i);  // chave i selecionada ou NULL
int  ambientcfg_catalogo_tem(const char *chave);
void ambientcfg_catalogo_alternar(const char *chave);  // max 3: a 4a nao entra
void ambientcfg_definir_catalogos(const char *const *chaves, int n);
// Escolha de esmaecer (V_ESMAECER) que o timeout oficial vira no descanso:
// 1min->2, 2->3, 5->4, 10->5, 15->6, 30->7 (6/7 so existem com a flag).
int  ambientcfg_escolha_esmaecer(void);
// Normalizacao pura (ambientModeStore.normalizeAmbientSettings) para teste.
int  ambientcfg_normaliza_timeout(int minutos);
#endif
#endif
