// Transporte HTTP do sync MDBList (o MdbSyncTransporte real do app):
// https://api.mdblist.com/ + Accept: application/json + Bearer do vinculo do
// perfil ativo (mdblistauth). Como o api() do web: 401 pede renovacao ao
// mdblistauth e repete UMA vez com o token novo; 401 de novo devolve 401 para
// cima (mdblist_authorization_revoked). X-Next-Cursor do cabecalho completa o
// pagination do payload. Sem rede nos testes: o fio e injetado.
#ifndef NV_MDBLISTREDE_H
#define NV_MDBLISTREDE_H

#include "mdblistsync.h"
#include "mdblistauth.h"

// Capture a fresh scope per sync. The caller keeps it alive through all pages.
MdbSyncTransporte mdblistrede_transporte(MbaEscopo *escopo);
// Scoped synchronous JSON POST; caller owns returned body. No redirects.
// NULL on failure; HTTP status including 409 is returned via status.
char *mdblistrede_postar(const MbaEscopo *escopo, const char *caminho,
                         const char *query, const char *json, int *status);

#endif
