// Collections route, backed by the synchronized native collection snapshot.
// Visual measurements follow collectionsScreen.js and components-63.css.
//
// MANAGEMENT SLICE (checkpoint 25 + #23): the native store has no account
// write, so the supported edits are LOCAL per collection, persisted in the
// active profile: display name (colecoes.c col_nome_* / col_local_*), tile
// shape (col_forma_local_*), pin-to-top (col_local_pin_*), collection order
// (col_local_ordem_*) and delete/restore (col_local_apagar/restaurar).
// Focus follows the official focusables in DOM order: "+ New Collection"
// first (the official mount default), then each card's reorder / edit /
// delete icon buttons. OK on reorder starts the move session (Up/Down move,
// OK Done confirms, Back cancels — collectionsScreen.js); edit opens the
// local editor; delete opens the official confirm dialog. The editor keeps
// the native-only fields (Use original name, Folders) that the local store
// needs; the official editor's folder/source management stays a #25 gap.
#ifdef NV_TPK_NUVIO_HOME
#include "colecoesui.h"
#include "colecoes.h"
#include "vertudo.h"
#include "teclado.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define C_BG .051f
#define C_CARD .133f
#define C_FOCUS .188f
#define C_SEC .702f   /* --text-secondary #b3b3b3 medido na captura */
#define LIST_TOP 216.0f
#define LIST_BOTTOM (NV_TELA_H-32.0f)   /* 5o cartao inteiro ate y1041 na captura */
#define CARD_H 146.0f
#define CARD_STEP 170.0f
static int opened, leave, focus, groups[COL_MAX], ngroups;
static int folderMode, folderFocus, folders[COL_MAX], nFolders;
static float scrollY;
static unsigned collectionRevision;
static int snapshotReady;
/* collection_ + the full 63-byte account groupId + NUL. */
#define COLECOESUI_KEY_SIZE 80
static char keys[COL_MAX][COLECOESUI_KEY_SIZE], titles[COL_MAX][128];
static char grupoIds[COL_MAX][COL_NOME_MAX];   // groupId do grupo ("" sem id)
/* Official focus starts on "+ New Collection" (collectionsScreen mount:
   focusKey || "new"); foco()==-1 while it holds. */
static int focusOnNew, iniciado;
/* Card actions in official card order: reorder, edit, delete — always-drawn
   icon buttons (components-63 .collections-action). */
enum { ACAO_REORDER = 0, ACAO_EDIT, ACAO_DELETE, ACAO_N };
static int actionSel;
/* Reorder session: Up/Down swap the moving card, OK confirms (persisted via
   col_local_ordem_definir), Back cancels restoring the saved order. */
static int reorderMode;
static char reorderChave[COLECOESUI_KEY_SIZE];
static char salvoKeys[COL_MAX][COLECOESUI_KEY_SIZE], salvoTitles[COL_MAX][128];
static char salvoGrupoIds[COL_MAX][COL_NOME_MAX];
static int salvoGroups[COL_MAX];
/* Delete confirmation dialog (NuvioDialog, collectionsScreen.confirmDelete):
   Delete (danger) first and focused, Cancel second. */
static int deleteMode, deleteFocus;
static char deleteChave[COL_NOME_MAX], deleteTitulo[128];
/* Name editor. `editorKey` is the collection groupId, the same identity the
   store uses, so a sync that rebuilds the snapshot keeps the edit on the same
   collection. */
static int editorMode, editorFocus, editorForma, editorPin, editorNovo;
/* Editor fields: Name, Tile Shape, Pin to Top, Use original name, Folders,
   Save, Cancel. The last two native-only rows keep the local rollback and
   the folder picker reachable after the card became icon-only (#23). */
enum { ED_NOME = 0, ED_FORMA, ED_PIN, ED_ORIGINAL, ED_PASTAS, ED_SALVAR, ED_CANCELAR, ED_N };
static char editorKey[COL_NOME_MAX], editorBuf[COL_NOME_MAX];
/* Ordem oficial do seletor de formato (Poster/Wide/Square); Left/Right e o
   OK sobre o campo ciclam nela. */
static const int FORMA_ORDEM[3] = { COL_FORMA_POSTER, COL_FORMA_PAISAGEM, COL_FORMA_QUADRADO };
static const char *formaNomeEditor(int f) {
  return f == COL_FORMA_POSTER ? "Poster" : f == COL_FORMA_QUADRADO ? "Square" : "Wide";
}
static void cicloFormaEditor(int delta) {
  int i;
  for (i = 0; i < 3; i++) if (FORMA_ORDEM[i] == editorForma) break;
  if (i == 3) i = 1;
  i = (i + delta + 3) % 3;
  editorForma = FORMA_ORDEM[i];
}
static void keepVisible(int row, int n);

/* Persisted-order key of a group: its groupId, or the screen key for a
   snapshot folder without one. */
static const char *chavePersist(int i) {
  return grupoIds[i][0] ? grupoIds[i] : keys[i];
}
static void build(void) {
  char focusedKey[COLECOESUI_KEY_SIZE] = "";
  unsigned revision = col_revisao();
  int i, n, changed;
  if (snapshotReady && revision == collectionRevision) return;
  changed = snapshotReady;
  n = col_n();
  if (ngroups && focus < ngroups)
    snprintf(focusedKey, sizeof focusedKey, "%s", keys[focus]);
  /* The picker stores snapshot indices. Close it if a sync changes that
     snapshot so OK cannot silently open a different folder. */
  if (changed && folderMode) { folderMode = 0; folderFocus = 0; }
  if (changed && reorderMode) reorderMode = 0;   // a sessao nao sobrevive a um snapshot novo
  if (changed && deleteMode) deleteMode = 0;
  ngroups = 0;
  for (i = 0; i < n && ngroups < COL_MAX; i++) {
    const ColFolder *f = col_folder(i); char key[COLECOESUI_KEY_SIZE]; int j;
    if (!f) continue;
    col_chave_pasta(f, key, sizeof key);
    for (j = 0; j < ngroups; j++) if (!strcmp(keys[j], key)) break;
    if (j == ngroups) {
      snprintf(keys[j], sizeof keys[j], "%s", key);
      snprintf(titles[j], sizeof titles[j], "%s", f->group[0] ? f->group : f->groupId[0] ? f->groupId : "Collection");
      snprintf(grupoIds[j], sizeof grupoIds[j], "%s", f->groupId);
      groups[j] = i; ngroups++;
    }
  }
  /* Colecoes locais vazias (criadas por "+ New Collection", ainda sem
     pasta) nao estao no snapshot: entram no fim com 0 pastas, salvo se um
     grupo do snapshot ja carrega o mesmo groupId. */
  { int ln = col_local_n(), li;
    for (li = 0; li < ln && ngroups < COL_MAX; li++) {
      char gid[COL_NOME_MAX] = "", tit[128] = "", chave[COLECOESUI_KEY_SIZE];
      const char *g = col_local_id(li), *t = col_local_titulo(li);
      int j;
      if (!g || !g[0]) continue;
      snprintf(gid, sizeof gid, "%s", g);
      if (t) snprintf(tit, sizeof tit, "%s", t);
      if (col_local_apagado(gid)) continue;
      snprintf(chave, sizeof chave, "collection_%s", gid);
      for (j = 0; j < ngroups; j++)
        if (!strcmp(grupoIds[j], gid) || !strcmp(keys[j], chave)) break;
      if (j < ngroups) continue;
      snprintf(keys[ngroups], sizeof keys[ngroups], "%s", chave);
      snprintf(titles[ngroups], sizeof titles[ngroups], "%s", tit[0] ? tit : gid);
      snprintf(grupoIds[ngroups], sizeof grupoIds[ngroups], "%s", gid);
      groups[ngroups] = -1; ngroups++;
    }
  }
  /* Pinned collections first (local pin flag), stable within each part. The
     focused-key restore below runs after this, so focus follows its card. */
  if (ngroups > 1) {
    int *ordem = malloc(sizeof(int) * (size_t)ngroups);
    char (*tempKeys)[COLECOESUI_KEY_SIZE] = malloc(sizeof keys[0] * (size_t)ngroups);
    char (*tempTitles)[128] = malloc(sizeof titles[0] * (size_t)ngroups);
    char (*tempIds)[COL_NOME_MAX] = malloc(sizeof grupoIds[0] * (size_t)ngroups);
    int *tempGroups = malloc(sizeof groups[0] * (size_t)ngroups);
    if (ordem && tempKeys && tempTitles && tempIds && tempGroups) {
      int m = 0, pass, j;
      for (pass = 0; pass < 2; pass++)
        for (i = 0; i < ngroups; i++) {
          int pin = grupoIds[i][0] && col_local_pin(grupoIds[i]);
          if (pin == (pass == 0)) ordem[m++] = i;
        }
      /* Ordem local gravada pelo reorder (#23), estavel dentro de cada parte. */
      for (j = 1; j < m; j++) {
        int v = ordem[j], b = j, pv = col_local_ordem_pos(chavePersist(v));
        while (b > 0 && col_local_ordem_pos(chavePersist(ordem[b - 1])) > pv) {
          ordem[b] = ordem[b - 1]; b--;
        }
        ordem[b] = v;
      }
      for (j = 0; j < m; j++) {
        memcpy(tempKeys[j], keys[ordem[j]], sizeof keys[0]);
        memcpy(tempTitles[j], titles[ordem[j]], sizeof titles[0]);
        memcpy(tempIds[j], grupoIds[ordem[j]], sizeof grupoIds[0]);
        tempGroups[j] = groups[ordem[j]];
      }
      memcpy(keys, tempKeys, sizeof keys[0] * (size_t)ngroups);
      memcpy(titles, tempTitles, sizeof titles[0] * (size_t)ngroups);
      memcpy(grupoIds, tempIds, sizeof grupoIds[0] * (size_t)ngroups);
      memcpy(groups, tempGroups, sizeof groups[0] * (size_t)ngroups);
    }
    free(ordem); free(tempKeys); free(tempTitles); free(tempIds); free(tempGroups);
  }
  if (focusedKey[0] && !focusOnNew) {
    for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], focusedKey)) { focus = i; break; }
  }
  if (ngroups && focus >= ngroups) focus = ngroups - 1;
  collectionRevision = revision;
  snapshotReady = 1;
}

int colecoesui_iniciar(void) {
  opened=1; leave=0; folderMode=0; folderFocus=0;
  editorMode=0; editorFocus=0; editorNovo=0; actionSel=ACAO_REORDER;
  reorderMode=0; deleteMode=0;
  /* A tela oficial e singleton: mount mantem o focusKey entre visitas
     (this.focusKey || "new"); so a primeira montagem cai no New. */
  if (!iniciado) { focusOnNew = 1; iniciado = 1; }
  build();
  if (!focusOnNew) keepVisible(focus,ngroups);
  return 1;
}
int colecoesui_quer_sair(void) { return leave; }
int colecoesui_grupos_n(void) { build(); return ngroups; }
int colecoesui_foco(void) { return focusOnNew ? -1 : focus; }
int colecoesui_foco_novo(void) { return focusOnNew; }
int colecoesui_reordenando(void) { return reorderMode; }
int colecoesui_apagando(void) { return deleteMode; }
int colecoesui_modo_pastas(void) { return folderMode; }
int colecoesui_pastas_n(void) { return nFolders; }
int colecoesui_foco_pasta(void) { return folderFocus; }
int colecoesui_editando(void) { return editorMode; }
int colecoesui_acao(void) { return actionSel; }
float colecoesui_scroll(void) { return scrollY; }
static void keepVisible(int row, int n) {
  float y=LIST_TOP+row*CARD_STEP-scrollY;
  if(y<LIST_TOP) scrollY=LIST_TOP+row*CARD_STEP-LIST_TOP;
  else if(y+CARD_H>LIST_BOTTOM) scrollY=LIST_TOP+row*CARD_STEP+CARD_H-LIST_BOTTOM;
  if(scrollY<0) scrollY=0;
  { float max=LIST_TOP+(n>0?n-1:0)*CARD_STEP+CARD_H-LIST_BOTTOM; if(max<0)max=0; if(scrollY>max) scrollY=max; }
}
/* groupId of the focused collection, or "" for a snapshot folder without one
   (the account editor always sends an id; a package row without one keeps
   its icons but its actions no-op, because a local name keyed by the title
   would move with the edit). */
static const char *grupoIdFoco(void) {
  if (focus < 0 || focus >= ngroups) return "";
  return grupoIds[focus];
}
static void abrirEditor(void) {
  const char *chave = grupoIdFoco();
  if (!chave[0]) return;
  build();   // current titles[] after any sync
  if (focus < 0 || focus >= ngroups) return;
  snprintf(editorKey, sizeof editorKey, "%s", grupoIds[focus]);
  if (!editorKey[0]) return;
  snprintf(editorBuf, sizeof editorBuf, "%s", titles[focus]);
  editorForma = col_forma_local(editorKey);
  if (editorForma < 0) editorForma = col_grupo_forma_chave(keys[focus]);
  editorPin = col_local_pin(editorKey);
  editorNovo = 0;
  editorFocus = ED_NOME;
  editorMode = 1;
}
/* "+ New Collection": the official route opens the editor for a null id.
   The local store creates the record on Save (col_local_criar); the empty
   collection then lists with 0 folders until it gains one (#25 editor). */
static void abrirEditorNovo(void) {
  static unsigned seq;
  int k;
  for (k = 0; k < 1000; k++) {
    snprintf(editorKey, sizeof editorKey, "local%lu-%u",
             (unsigned long)SDL_GetTicks(), ++seq);
    if (!col_local_tem(editorKey) && !col_local_apagado(editorKey)) break;
  }
  if (k == 1000) return;
  editorBuf[0] = 0;
  editorForma = COL_FORMA_POSTER;
  editorPin = 0;
  editorNovo = 1;
  editorFocus = ED_NOME;
  editorMode = 1;
}
static void abrirDialogoApagar(void) {
  const char *chave = grupoIdFoco();
  if (!chave[0] || focus < 0 || focus >= ngroups) return;
  snprintf(deleteChave, sizeof deleteChave, "%s", chave);
  snprintf(deleteTitulo, sizeof deleteTitulo, "%s", titles[focus]);
  deleteFocus = 0;   // Delete primeiro e focado (initialFocusIndex padrao)
  deleteMode = 1;
}
/* Reorder session (collectionsScreen.startReorder/moveCollection): swaps
   entries in place; confirm persists the order, cancel restores it. */
static void trocaGrupo(int a, int b) {
  char tKey[COLECOESUI_KEY_SIZE], tTit[128], tId[COL_NOME_MAX]; int tGr;
  memcpy(tKey, keys[a], sizeof tKey); memcpy(keys[a], keys[b], sizeof tKey); memcpy(keys[b], tKey, sizeof tKey);
  memcpy(tTit, titles[a], sizeof tTit); memcpy(titles[a], titles[b], sizeof tTit); memcpy(titles[b], tTit, sizeof tTit);
  memcpy(tId, grupoIds[a], sizeof tId); memcpy(grupoIds[a], grupoIds[b], sizeof tId); memcpy(grupoIds[b], tId, sizeof tId);
  tGr = groups[a]; groups[a] = groups[b]; groups[b] = tGr;
}
static void iniciarReorder(void) {
  if (focusOnNew || focus < 0 || focus >= ngroups) return;
  memcpy(salvoKeys, keys, sizeof keys);
  memcpy(salvoTitles, titles, sizeof titles);
  memcpy(salvoGrupoIds, grupoIds, sizeof grupoIds);
  memcpy(salvoGroups, groups, sizeof groups);
  snprintf(reorderChave, sizeof reorderChave, "%s", keys[focus]);
  actionSel = ACAO_REORDER;
  reorderMode = 1;
}
static void moverReorder(int delta) {
  int i, j;
  for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], reorderChave)) break;
  j = i + delta;
  if (i >= ngroups || j < 0 || j >= ngroups) return;
  trocaGrupo(i, j);
  focus = j;
  keepVisible(focus, ngroups);
}
static void cancelarReorder(void) {
  int i;
  memcpy(keys, salvoKeys, sizeof keys);
  memcpy(titles, salvoTitles, sizeof titles);
  memcpy(grupoIds, salvoGrupoIds, sizeof grupoIds);
  memcpy(groups, salvoGroups, sizeof groups);
  reorderMode = 0;
  for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], reorderChave)) { focus = i; break; }
}
static void confirmarReorder(void) {
  const char *chaves[COL_MAX];
  int i;
  for (i = 0; i < ngroups; i++) chaves[i] = chavePersist(i);
  reorderMode = 0;
  col_local_ordem_definir(chaves, ngroups);   // revisao++ -> build() reaplica
}
static void abrirTeclado(void) {
  /* Letters in both cases, digits, space and the punctuation collection names
     actually use. The shared modal turns the two cases into layers. */
  teclado_abrir_com("Collection name", "Enter a display name for this collection",
                    COL_NOME_MAX - 1,
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-_&'!?()",
                    editorBuf);
  teclado_tipo(TECLADO_TIPO_TEXTO);
  teclado_permitir_vazio(0);
}
/* The shared keyboard closes on its own OK. Poll its result here and in the
   draw loop: app.c has no colecoesui_atualizar() call, and the .tpk IME can
   close without a following SDL key event. */
static void lerTecladoEditor(void) {
  int r;
  if (!editorMode) return;
  r = teclado_resultado();
  if (r == TECLADO_PRONTO) {
    snprintf(editorBuf, sizeof editorBuf, "%s", teclado_texto());
    editorFocus = ED_SALVAR;   // land on Save, as the official editor submits from there
  } else if (r == TECLADO_CANCELOU) {
    editorFocus = ED_NOME;     // keep the previous name; Back still cancels the editor
  }
}
static void salvarEditor(void) {
  if (!editorBuf[0]) { editorFocus = ED_NOME; return; }
  if (editorNovo) {
    if (!col_local_criar(editorKey, editorBuf)) { editorFocus = ED_NOME; return; }
  } else if (col_local_tem(editorKey)) {
    if (!col_local_renomear(editorKey, editorBuf)) { editorFocus = ED_NOME; return; }
  } else if (!col_nome_editar(editorKey, editorBuf)) { editorFocus = ED_NOME; return; }
  col_forma_local_definir(editorKey, editorForma);   // formato do bloco (25)
  col_local_pin_definir(editorKey, editorPin);       // pin local (25)
  editorMode = 0;
  if (editorNovo) {
    char chave[COLECOESUI_KEY_SIZE];
    int i;
    editorNovo = 0;
    snprintf(chave, sizeof chave, "collection_%s", editorKey);
    build();
    focusOnNew = 0;
    focus = 0;   // fallback: nunca deixar o cursor num cartao arbitrario pos-rebuild
    for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], chave)) { focus = i; break; }
    keepVisible(focus, ngroups);
  }
  actionSel = ACAO_REORDER;
}
/* "Use original name" (editor field): drops this profile's name override
   and shows the snapshot title again in the field. */
static void restaurarNomeEditor(void) {
  int i;
  if (editorNovo || !editorKey[0]) return;
  col_nome_restaurar(editorKey);
  build();
  for (i = 0; i < ngroups; i++)
    if (!strcmp(grupoIds[i], editorKey)) {
      snprintf(editorBuf, sizeof editorBuf, "%s", titles[i]);
      break;
    }
}
/* "Folders" (editor field): leaves the editor into the native folder
   picker for this collection (single folder opens it directly). */
static void abrirPastasEditor(void) {
  int i, idx = -1;
  build();
  for (i = 0; i < ngroups; i++) if (!strcmp(grupoIds[i], editorKey)) { idx = i; break; }
  if (idx < 0) return;
  nFolders = col_grupo_chave(keys[idx], folders, COL_MAX);
  if (!nFolders) return;
  editorMode = 0; editorNovo = 0;
  focus = idx;
  if (nFolders == 1) {
    const ColFolder *f = col_folder(folders[0]);
    if (f) vertudo_colecao(f);
  } else { folderMode = 1; folderFocus = 0; scrollY = 0; }
}
void colecoesui_evento(const SDL_Event *e) {
  if (!opened || e->type != SDL_KEYDOWN) return;
  lerTecladoEditor();
  if (editorMode) {
    if (teclado_aberto()) { teclado_evento(e); return; }
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        editorMode = 0; editorNovo = 0; editorFocus = ED_NOME; break;
      case SDLK_UP:
        if (editorFocus > ED_NOME) editorFocus--;
        break;
      case SDLK_DOWN:
        if (editorFocus < ED_CANCELAR) editorFocus++;
        break;
      case SDLK_LEFT:
        if (editorFocus == ED_FORMA) cicloFormaEditor(-1);
        else if (editorFocus == ED_PIN) editorPin = !editorPin;
        else if (editorFocus > ED_NOME) editorFocus--;
        break;
      case SDLK_RIGHT:
        if (editorFocus == ED_FORMA) cicloFormaEditor(1);
        else if (editorFocus == ED_PIN) editorPin = !editorPin;
        else if (editorFocus < ED_CANCELAR) editorFocus++;
        break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        if (editorFocus == ED_NOME) abrirTeclado();
        else if (editorFocus == ED_FORMA) cicloFormaEditor(1);
        else if (editorFocus == ED_PIN) editorPin = !editorPin;
        else if (editorFocus == ED_ORIGINAL) restaurarNomeEditor();
        else if (editorFocus == ED_PASTAS) abrirPastasEditor();
        else if (editorFocus == ED_SALVAR) salvarEditor();
        else { editorMode = 0; editorNovo = 0; editorFocus = ED_NOME; }
        break;
      default: break;
    }
    return;
  }
  if (col_revisao() != collectionRevision) { build(); return; }
  /* Dialogo de apacao: sozinho na tela ate confirmar ou cancelar. */
  if (deleteMode) {
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        deleteMode = 0; break;
      case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT:
        deleteFocus = deleteFocus ? 0 : 1; break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        deleteMode = 0;
        if (!deleteFocus) {
          col_local_apagar(deleteChave);
          focusOnNew = 1;   // oficial: apos apagar, o foco volta para "+ New Collection"
          actionSel = ACAO_REORDER;
        }
        break;
      default: break;
    }
    return;
  }
  /* Sessao de reorder: Up/Down movem, Left/Right ignorados, OK confirma. */
  if (reorderMode) {
    switch (e->key.keysym.sym) {
      case SDLK_UP: moverReorder(-1); break;
      case SDLK_DOWN: moverReorder(1); break;
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        cancelarReorder(); keepVisible(focus, ngroups); break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (!e->key.repeat) confirmarReorder();
        break;
      default: break;
    }
    return;
  }
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
      if(folderMode){folderMode=0;keepVisible(focus,ngroups);} else leave=1; break;
    case SDLK_UP:
      if(folderMode){if(folderFocus>0)folderFocus--;keepVisible(folderFocus,nFolders);}
      else if(focusOnNew){ /* ja esta no topo */ }
      else if(focus>0){focus--;keepVisible(focus,ngroups);}
      else { focusOnNew = 1; scrollY = 0; }
      break;
    case SDLK_DOWN:
      if(folderMode){if(folderFocus+1<nFolders)folderFocus++;keepVisible(folderFocus,nFolders);}
      else if(focusOnNew){
        if(ngroups){ focusOnNew = 0; if(focus >= ngroups) focus = 0;
          actionSel = ACAO_REORDER; keepVisible(focus,ngroups); }
      }
      else if(focus+1<ngroups){focus++;keepVisible(focus,ngroups);}
      break;
    case SDLK_LEFT:
      if (!folderMode && !focusOnNew && actionSel > ACAO_REORDER) actionSel--;
      break;
    case SDLK_RIGHT:
      if (!folderMode && !focusOnNew && actionSel < ACAO_DELETE) actionSel++;
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (folderMode) {
        if (folderFocus<nFolders) {
          const ColFolder *f=col_folder(folders[folderFocus]); if(f) vertudo_colecao(f);
        }
      } else if (focusOnNew) {
        abrirEditorNovo();
      } else if (ngroups && actionSel == ACAO_REORDER) {
        iniciarReorder();
      } else if (ngroups && actionSel == ACAO_EDIT) {
        abrirEditor();
      } else if (ngroups && actionSel == ACAO_DELETE) {
        abrirDialogoApagar();
      }
      break;
    default: break;
  }
}

static void desenharEditor(Uint32 agora, float dt) {
  float x=96, y=48, w=NV_TELA_W-208;   /* borda direita 1808 medida na captura */
  gfx_cor((GfxRect){0,0,NV_TELA_W,NV_TELA_H},0,C_BG,C_BG,C_BG,1);
  { TxtLinha t=txt_linha(TXT_V2_TIT,editorNovo?"New Collection":"Edit Collection",255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
  { TxtLinha t=txt_linha(TXT_V2_24,"Name, tile shape and pin stay on this TV and this profile",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
  { float fy=y+168, bg=editorFocus==ED_NOME?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,96},24.0f/96.0f,bg,bg,bg,1);
    if(editorFocus==ED_NOME) gfx_anel((GfxRect){x,fy,w,96},24.0f/96.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,editorBuf[0]?editorBuf:"Collection name",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+30,1); } }
  { float fy=y+280, bg=editorFocus==ED_FORMA?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==ED_FORMA) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Tile Shape",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,formaNomeEditor(editorForma),200,200,200,255); txt_desenhar_alpha(t,x+w-220,fy+20,1); } }
  { float fy=y+368, bg=editorFocus==ED_PIN?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==ED_PIN) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Pin to Top",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,editorPin?"On":"Off",200,200,200,255); txt_desenhar_alpha(t,x+w-220,fy+20,1); } }
  { float fy=y+456, bg=editorFocus==ED_ORIGINAL?C_FOCUS:C_CARD;
    int tem = !editorNovo && editorKey[0] && col_nome_tem(editorKey);
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==ED_ORIGINAL) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Use original name",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,tem?"Renamed on this TV":"-",200,200,200,255); txt_desenhar_alpha(t,x+w-320,fy+20,1); } }
  { float fy=y+544, bg=editorFocus==ED_PASTAS?C_FOCUS:C_CARD;
    char valor[64] = "-";
    int i, cnt = 0;
    for(i=0;i<ngroups;i++) if(!strcmp(grupoIds[i],editorKey)) { static int ix[COL_MAX]; cnt = editorNovo ? 0 : col_grupo_chave(keys[i],ix,COL_MAX); break; }
    if(!editorNovo) snprintf(valor,sizeof valor,"%d folder(s)",cnt);
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==ED_PASTAS) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Folders",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,valor,200,200,200,255); txt_desenhar_alpha(t,x+w-220,fy+20,1); } }
  { float by=y+632, bw=260, gap=24;
    gfx_cor((GfxRect){x,by,bw,72},24.0f/72.0f,editorFocus==ED_SALVAR?C_FOCUS:C_CARD,editorFocus==ED_SALVAR?C_FOCUS:C_CARD,editorFocus==ED_SALVAR?C_FOCUS:C_CARD,1);
    if(editorFocus==ED_SALVAR) gfx_anel((GfxRect){x,by,bw,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Save",255,255,255,255); txt_desenhar_alpha(t,x+80,by+20,1); }
    gfx_cor((GfxRect){x+bw+gap,by,bw,72},24.0f/72.0f,editorFocus==ED_CANCELAR?C_FOCUS:C_CARD,editorFocus==ED_CANCELAR?C_FOCUS:C_CARD,editorFocus==ED_CANCELAR?C_FOCUS:C_CARD,1);
    if(editorFocus==ED_CANCELAR) gfx_anel((GfxRect){x+bw+gap,by,bw,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Cancel",255,255,255,255); txt_desenhar_alpha(t,x+bw+gap+62,by+20,1); } }
  { TxtLinha t=txt_linha(TXT_V2_24,"OK on the name opens the keyboard · Left/Right changes shape or pin · Back cancels",179,179,179,255); txt_desenhar_alpha(t,x,y+728,1); }
  if (teclado_aberto()) { teclado_atualizar(dt, agora); teclado_desenhar(agora); }
}

/* ---- Icon glyphs drawn with rects (no material-icons font on the TV):
   sizes measured from the official capture ink (32x24 reorder bars,
   32x30 pencil, 24x30 trash, centered in each 88x80 action button). ---- */
static void glifoReorder(float cx, float cy, float r, float g, float b) {
  int k;
  for (k = 0; k < 4; k++)
    gfx_cor((GfxRect){cx - 16, cy - 12 + k * 7.0f, 32, 4}, 0.0f, r, g, b, 1.0f);
}
static void traco(float x0, float y0, float x1, float y1, float esp,
                  float r, float g, float b) {
  int i, n = 32;
  for (i = 0; i <= n; i++) {
    float fx = x0 + (x1 - x0) * i / n, fy = y0 + (y1 - y0) * i / n;
    gfx_cor((GfxRect){fx - esp * .5f, fy - esp * .5f, esp, esp}, 0.0f, r, g, b, 1.0f);
  }
}
static void glifoPapel(float cx, float cy, float r, float g, float b) {
  /* Pencil: thick diagonal stroke, stepped tip at the top-right end. */
  traco(cx - 12, cy + 11, cx + 8, cy - 9, 7.0f, r, g, b);
  traco(cx + 8, cy - 9, cx + 11, cy - 12, 4.0f, r, g, b);
  traco(cx + 11, cy - 12, cx + 14, cy - 15, 2.0f, r, g, b);
}
static void glifoLixeira(float cx, float cy, float r, float g, float b, float bg) {
  gfx_cor((GfxRect){cx - 5, cy - 16, 10, 4}, 0.0f, r, g, b, 1.0f);          /* asa */
  gfx_cor((GfxRect){cx - 12, cy - 11, 24, 4}, 0.0f, r, g, b, 1.0f);         /* tampa */
  gfx_cor((GfxRect){cx - 10, cy - 7, 20, 24}, 0.0f, r, g, b, 1.0f);         /* corpo */
  gfx_cor((GfxRect){cx - 7, cy - 2, 4, 14}, 0.0f, bg, bg, bg, 1.0f);        /* fendas */
  gfx_cor((GfxRect){cx + 3, cy - 2, 4, 14}, 0.0f, bg, bg, bg, 1.0f);
}
/* One 88x80 official action button. Unfocused it shares the card fill (no
   paint); focused: focus-bg + 2px inset ring, danger icon in #cf6679. */
static void botaoAcao(float bx, float by, int qual, int focado) {
  float r = C_SEC, g = C_SEC, b = C_SEC, bg = C_CARD;
  if (focado) {
    r = g = b = .961f;
    if (qual == ACAO_DELETE) { r = .812f; g = .4f; b = .475f; }
    bg = C_FOCUS;
    gfx_cor((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, bg, bg, bg, 1.0f);
    gfx_anel((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
  }
  if (qual == ACAO_REORDER) glifoReorder(bx + 44, by + 40, r, g, b);
  else if (qual == ACAO_EDIT) glifoPapel(bx + 44, by + 40, r, g, b);
  else glifoLixeira(bx + 44, by + 40, r, g, b, bg);
}
/* "+ New Collection" header button (components-63 .collections-new):
   76 tall measured, radius 20, padding 20/32, gap 12, plus icon 36. */
static void desenharBotaoNovo(float x, float y, float w) {
  TxtLinha t = txt_linha(TXT_V2_28, "New Collection", 255, 255, 255, 255);
  float bw = 32 + 36 + 12 + t.w + 32, bx = x + w - bw, by = y;
  float fundo = focusOnNew ? C_FOCUS : C_CARD;
  float cor = focusOnNew ? .961f : 1.0f;
  int r = cor * 255.0f;
  gfx_cor((GfxRect){bx, by, bw, 76}, 20.0f / 76.0f, fundo, fundo, fundo, 1.0f);
  if (focusOnNew) gfx_anel((GfxRect){bx, by, bw, 76}, 20.0f / 76.0f, 2, 1, 1, 1, 1);
  gfx_icone((GfxRect){bx + 32, by + 20, 36, 36}, "aj_plus", cor, cor, cor, 1.0f);
  t = txt_linha(TXT_V2_28, "New Collection", r, r, r, 255);
  txt_desenhar_alpha(t, bx + 32 + 36 + 12, by + (76 - t.h) * .5f, 1);
}
/* Delete confirmation (NuvioDialog): scrim .84, panel 42vw radius 32
   padding 48 bg #1a1a1a, title 40, subtitle 28 #b3b3b3, full-width pill
   buttons 80 tall gap 32 (Delete danger first, Cancel second). */
static void desenharDialogoApagar(void) {
  float pw = NV_TELA_W * .42f, px = (NV_TELA_W - pw) * .5f;
  float pad = 48, cw = pw - 2 * pad;
  char sub[256];
  int linhas = 1;
  float ph, py, ty, sy;
  snprintf(sub, sizeof sub, "This will permanently delete \"%s\". This cannot be undone.", deleteTitulo);
  /* count wrapped lines at 28px */
  { const char *p = sub; float larg = 0; int ult = -1;
    (void)ult;
    while (*p) {
      const char *q = p; char pal[64]; int n = 0;
      while (*q && *q != ' ' && n < 63) pal[n++] = *q++;
      pal[n] = 0;
      float pw2 = txt_largura(TXT_V2_28, pal) + (larg > 0 ? txt_largura(TXT_V2_28, " ") : 0);
      if (larg > 0 && larg + pw2 > cw) { linhas++; larg = pw2; }
      else larg += pw2;
      p = *q == ' ' ? q + 1 : q;
    } }
  ph = pad + 48 + 16 + linhas * 40 + 32 + 80 + 32 + 80 + pad;
  py = (NV_TELA_H - ph) * .5f;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0.0f, 0, 0, 0, .84f);
  gfx_cor((GfxRect){px, py, pw, ph}, 32.0f / ph, .102f, .102f, .102f, 1.0f);
  gfx_anel((GfxRect){px, py, pw, ph}, 32.0f / ph, 2, 1, 1, 1, .06f);
  ty = py + pad;
  { TxtLinha t = txt_linha(TXT_V2_INSP, "Delete Collection?", 255, 255, 255, 255); txt_desenhar_alpha(t, px + pad, ty, 1); }
  sy = ty + 48 + 16;
  { const char *p = sub; float cy2 = sy;
    while (*p) {
      char linha[256] = ""; const char *q = p;
      while (*q) {
        const char *r = q; char pal[64]; int n = 0;
        while (*r && *r != ' ' && n < 63) pal[n++] = *r++;
        pal[n] = 0;
        { char teste[256]; snprintf(teste, sizeof teste, "%s%s%s", linha, linha[0] ? " " : "", pal);
          if (linha[0] && txt_largura(TXT_V2_28, teste) > cw) break;
          snprintf(linha, sizeof linha, "%s", teste); }
        q = *r == ' ' ? r + 1 : r;
        if (!*r) break;
      }
      { TxtLinha t = txt_linha(TXT_V2_28, linha, 179, 179, 179, 255); txt_desenhar_alpha(t, px + pad, cy2, 1); }
      cy2 += 40;
      p = q;
      if (!*p) break;
    } }
  { float by = sy + linhas * 40 + 32; int k;
    for (k = 0; k < 2; k++) {
      int foc = deleteFocus == k;
      float bg = foc ? 1.0f : (k == 0 ? .29f : .141f);
      float br = bg, bg2 = bg, bb = bg;
      int tr = foc ? 18 : 255;
      if (!foc && k == 0) { br = .29f; bg2 = .137f; bb = .137f; }
      gfx_cor((GfxRect){px + pad, by, cw, 80}, .5f, br, bg2, bb, 1.0f);
      { TxtLinha t = txt_linha(TXT_V2_28, k == 0 ? "Delete" : "Cancel", tr, tr, tr, 255);
        txt_desenhar_alpha(t, px + pad + 32, by + (80 - t.h) * .5f, 1); }
      by += 80 + 32;
    } }
}

void colecoesui_desenhar(Uint32 agora) {
  int i; float x=96, y=48, w=NV_TELA_W-208;   /* borda direita 1808 medida na captura */
  static Uint32 ultimoQuadro;
  float dt = ultimoQuadro ? (float)(agora - ultimoQuadro) / 1000.0f : 0.0f;
  ultimoQuadro = agora;
  if (dt < 0.0f || dt > 0.25f) dt = 0.0f;
  build();
  lerTecladoEditor();
  if (editorMode) { desenharEditor(agora, dt); return; }
  gfx_cor((GfxRect){0,0,NV_TELA_W,NV_TELA_H},0,C_BG,C_BG,C_BG,1);
  if(folderMode && focus<ngroups){
    { TxtLinha t=txt_linha(TXT_V2_TIT,titles[focus],255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_28,"Folders",179,179,179,255); txt_desenhar_alpha(t,x,y+88,1); }
  } else {
    { TxtLinha t=txt_linha(TXT_V2_TIT,"Collections",255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_28,"Create and manage your custom collections",179,179,179,255); txt_desenhar_alpha(t,x,y+91,1); }
    desenharBotaoNovo(x, y, w);
  }
  if(folderMode){
    gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
    for(i=0;i<nFolders;i++){
      const ColFolder *f=col_folder(folders[i]); float cy=LIST_TOP+i*CARD_STEP-scrollY;
      float bg=i==folderFocus?C_FOCUS:C_CARD;
      if(!f || cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
      gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,bg,bg,bg,1);
      if(i==folderFocus)gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
      { TxtLinha t=txt_linha(TXT_V2_ROT,f->title,255,255,255,255); txt_desenhar_alpha(t,x+40,cy+32,1); }
    }
    gfx_sem_recorte();
    return;
  }
  if (!ngroups) {
    TxtLinha t=txt_linha(TXT_V2_28,"No collections yet. Create one to organize your catalogs.",179,179,179,255); txt_desenhar_alpha(t,x,LIST_TOP+24,1); return;
  }
  gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
  for (i=0;i<ngroups;i++) {
    float cy=LIST_TOP+i*CARD_STEP-scrollY;
    if(cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
    int idx[COL_MAX], count=col_grupo_chave(keys[i],idx,COL_MAX);
    int pin = grupoIds[i][0] && col_local_pin(grupoIds[i]);
    int movendo = reorderMode && !strcmp(keys[i], reorderChave);
    gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,C_CARD,C_CARD,C_CARD,1);
    if(movendo) gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,titles[i],255,255,255,255); txt_desenhar_alpha(t,x+40,cy+35,1); }
    { char sub[128];
      snprintf(sub,sizeof sub,"%d folder(s)",count);
      if(pin){ size_t n=strlen(sub); snprintf(sub+n,sizeof sub-n,"%s"," · Pinned"); }
      TxtLinha t=txt_linha(TXT_V2_24,sub,179,179,179,255); txt_desenhar_alpha(t,x+40,cy+85,1); }
    /* Icon actions always visible on every card (official), right-aligned
       in the 40px card padding: reorder/edit/delete 88x80, gap 12. During a
       reorder session the other cards lock and the moving card shows Done. */
    { float rightEdge = x + w - 40, by = cy + 33;
      if (reorderMode) {
        if (movendo) {
          TxtLinha t = txt_linha(TXT_V2_28, "Done", 245, 245, 245, 255);
          float bw2 = 24 + 36 + 10 + t.w + 24, bx2 = rightEdge - bw2;
          gfx_cor((GfxRect){bx2,by,bw2,80},20.0f/80.0f,C_FOCUS,C_FOCUS,C_FOCUS,1);
          gfx_anel((GfxRect){bx2,by,bw2,80},20.0f/80.0f,2,1,1,1,1);
          gfx_icone((GfxRect){bx2 + 24, by + 22, 36, 36}, "aj_check", .961f, .961f, .961f, 1.0f);
          txt_desenhar_alpha(t, bx2 + 24 + 36 + 10, by + (80 - t.h) * .5f, 1);
        }
      } else {
        int linhaFoc = !focusOnNew && i == focus;
        botaoAcao(rightEdge - 288, by, ACAO_REORDER, linhaFoc && actionSel == ACAO_REORDER);
        botaoAcao(rightEdge - 188, by, ACAO_EDIT, linhaFoc && actionSel == ACAO_EDIT);
        botaoAcao(rightEdge - 88, by, ACAO_DELETE, linhaFoc && actionSel == ACAO_DELETE);
      } }
  }
  gfx_sem_recorte();
  if (deleteMode) desenharDialogoApagar();
}
#endif
