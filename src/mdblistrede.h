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

#endif
