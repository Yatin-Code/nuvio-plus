// Ciclo de sincronizacao do tracking MDBList no app: o retrato por perfil,
// o TTL de 15 minutos do web, o recuo de 1 minuto depois de falha e o fio que
// roda mdblistsync_sincronizar com o transporte real. O consumo (Continuar
// assistindo, irmaos do calendario) le o retrato publicado por aqui.
// O passo mora no mesmo gancho do quadro que o mdblistauth_passo.
#ifndef NV_MDBLISTCICLO_H
#define NV_MDBLISTCICLO_H

#include "mdblistauth.h"
#include "mdblistsync.h"

void mdblistciclo_passo(unsigned agoraMs);
void mdblistciclo_notas(int incluir); // called when personal ratings choice changes
void mdblistciclo_perfil(int perfil);      // troca de perfil no app
int  mdblistciclo_inicializado(void);      // retrato valido em memoria
long long mdblistciclo_checado_em(void);   // checkedAt do ultimo ciclo bom
// Locked scope-checked mutations for verified scrobble receipts (T135/S256).
// Returns 1 if applied to the active scoped snapshot, 0 if skipped/stale/OOM.
int  mdblistciclo_aplicar_scrobble(const MbaEscopo *escopo, const MdbTrackLinha *linha,
                                   int acaoStart, int watched, long long updatedAtMs);
void mdblistciclo_invalidar(const MbaEscopo *escopo);
void mdblistciclo_invalidar_balde(const MbaEscopo *escopo, int assistidos, int playback, int notas);
int  mdblistciclo_remover_playback(const MbaEscopo *escopo, const MdbIds *ids,
                                   int season, int episode);
int  mdblistciclo_aplicar_nota(const MbaEscopo *escopo, const MdbSyncNota *nota, int remover);
int  mdblistciclo_aplicar_historico(const MbaEscopo *escopo, const MdbAlvo *alvos, int nAlvos,
                                    const MdbAlvo *confirmados, int nConf,
                                    int remove, int completo, int precisaSnapshot);

// Copia profunda do retrato em vigor (o consumidor da fileira CW); ponteiros
// malloc liberados pelo chamador. 0 sem retrato valido desta conta.
int  mdblistciclo_retrato_copiar(MdbTrackLinha **assistidos, int *nAssistidos,
                                 MdbTrackLinha **playback, int *nPlayback,
                                 MdbTrackDrop **drops, int *nDrops);

// Testes injetam o transporte (e o relogio); producao usa o mdblistrede.
void mdblistciclo_definir_transporte(const MdbSyncTransporte *t);

#endif
