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

// Testes injetam o transporte (e o relogio); producao usa o mdblistrede.
void mdblistciclo_definir_transporte(const MdbSyncTransporte *t);

#endif
