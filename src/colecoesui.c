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
/* Collection editor (#25, collectionEditorScreen.js renderMainEditor).
   `editorKey` is the collection groupId, the same identity the store uses, so
   a sync that rebuilds the snapshot keeps the edit on the same collection.
   The editor edits a DRAFT (title, backdrop, pin, focus glow, view mode,
   show-all tab, tile-shape override, folders list); nothing reaches the
   store until Save, and leaving dirty opens the official unsaved dialog.
   Focus follows the official focusables in DOM order: Row Title, Backdrop
   Image, Pin Above Catalogs, Focus Glow, View Mode, Show "All" Tab (Tabs
   only), then the native Tile Shape / Use-original-name rows, then each
   folder card's reorder/edit/delete icons, Add Folder, Save, Back.
   editorFocus is the sequential index into that dynamic list. */
static int editorMode, editorFocus, editorForma, editorPin, editorNovo;
static char editorKey[COL_NOME_MAX], editorBuf[COL_NOME_MAX];
static char editorBackdrop[512];
static int editorGlow, editorView, editorShowAll, editorUsarOriginal;
static char editorTituloOriginal[128];
static float editorScroll;
enum { EDK_TITULO = 0, EDK_BACKDROP, EDK_PIN, EDK_GLOW, EDK_VIEW, EDK_SHOWALL,
       EDK_FORMA, EDK_ORIGINAL, EDK_REORDER, EDK_EDIT, EDK_DELETE,
       EDK_ADD, EDK_SAVE, EDK_BACK, EDK_N };
/* Draft folder: a snapshot folder by identity (id), shown with its title and
   source count; `fonteIdx` is its snapshot index for the preview/add copy. */
#define ED_PASTAS_MAX 256
typedef struct { char id[96]; char titulo[128]; int fonteIdx; int nFontes; int adicionada; } EdPasta;
static EdPasta editorPastas[ED_PASTAS_MAX], editorPastasSalvo[ED_PASTAS_MAX];
static char editorPastasOrig[ED_PASTAS_MAX][96];
static int editorNPastas, editorNPastasOrig, editorReordena = -1, editorNPastasReord;
static unsigned editorHashInicial;
static int editorCampo;   /* teclado: 0 titulo, 1 backdrop */
/* Editor dialogs: 1 unsaved changes, 2 delete folder (NuvioDialog). */
enum { EDLG_NENHUM = 0, EDLG_SALVAR, EDLG_APAGAR_PASTA };
static int editorDlg, editorDlgFoco, editorDlgPasta;
static int pickMode, pickFocus, pickList[COL_MAX], nPick;
static float pickScroll;
int colecoesui_editor_foco(void) { return editorFocus; }
int colecoesui_editor_dialogo(void) { return editorDlg; }
int colecoesui_editor_pastas(void) { return editorNPastas; }
static const char *VIEW_NOMES[3] = { "Tabs", "Rows", "Follow Layout" };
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
static void traco(float x0, float y0, float x1, float y1, float esp, float r, float g, float b);
static void botaoAcao(float bx, float by, int qual, int focado);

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
  editorMode=0; editorFocus=0; editorNovo=0; editorDlg=EDLG_NENHUM; pickMode=0; editorReordena=-1; actionSel=ACAO_REORDER;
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
#define ED_TOPO 208.0f
#define ED_LINHA_H 120.0f
#define ED_LINHA_PITCH 136.0f
#define ED_CARD_H 100.0f
#define ED_CARD_PITCH 116.0f
static int ed_tem_original(void) {
  return !editorNovo && editorKey[0] && col_nome_tem(editorKey);
}
static int ed_base_pastas(void) {
  return 5 + (editorView == 0) + 1 + (ed_tem_original() ? 1 : 0);
}
static int ed_total(void) { return ed_base_pastas() + editorNPastas * 3 + 3; }
static int ed_resolve(int idx, int *pasta) {
  int seq[8], ns = 0, base, rel;
  if (pasta) *pasta = -1;
  seq[ns++] = EDK_TITULO; seq[ns++] = EDK_BACKDROP; seq[ns++] = EDK_PIN;
  seq[ns++] = EDK_GLOW; seq[ns++] = EDK_VIEW;
  if (editorView == 0) seq[ns++] = EDK_SHOWALL;
  seq[ns++] = EDK_FORMA;
  if (ed_tem_original()) seq[ns++] = EDK_ORIGINAL;
  if (idx < ns) return seq[idx];
  base = ns;
  if (idx < base + editorNPastas * 3) {
    rel = idx - base;
    if (pasta) *pasta = rel / 3;
    return rel % 3 == 0 ? EDK_REORDER : rel % 3 == 1 ? EDK_EDIT : EDK_DELETE;
  }
  rel = idx - base - editorNPastas * 3;
  return rel == 0 ? EDK_ADD : rel == 1 ? EDK_SAVE : EDK_BACK;
}
static int ed_texto_tem(const char *s) {
  if (!s) return 0;
  while (*s) { if (*s != ' ' && *s != '\t') return 1; s++; }
  return 0;
}
static int ed_pode_salvar(void) {
  return ed_texto_tem(editorBuf) && editorNPastas > 0;
}
int colecoesui_editor_salvavel(void) { return ed_pode_salvar(); }
static unsigned ed_hash(void) {
  unsigned h = 2166136261u;
  const char *partes[4];
  int nums[8], i;
  char idbuf[8];
  partes[0] = editorBuf; partes[1] = editorBackdrop;
  partes[2] = editorTituloOriginal; partes[3] = editorUsarOriginal ? "1" : "0";
  for (i = 0; i < 4; i++) { const char *p = partes[i]; while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; } h ^= 0xffu; h *= 16777619u; }
  nums[0] = editorPin; nums[1] = editorGlow; nums[2] = editorView;
  nums[3] = editorShowAll; nums[4] = editorForma; nums[5] = editorNPastas;
  nums[6] = editorNovo; nums[7] = 0;
  for (i = 0; i < 8; i++) { snprintf(idbuf, sizeof idbuf, "%d", nums[i]); { const char *p = idbuf; while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; } h ^= 0xf0u; h *= 16777619u; } }
  for (i = 0; i < editorNPastas; i++) {
    const char *p = editorPastas[i].id;
    while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; }
    p = editorPastas[i].titulo;
    while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; }
    h ^= (unsigned)(editorPastas[i].adicionada ? 0x51u : 0x61u); h *= 16777619u;
  }
  return h;
}
static int ed_sujo(void) { return ed_hash() != editorHashInicial; }
static float ed_top(int idx) {
  int base = ed_base_pastas();
  float cab;
  if (idx < base) return ED_TOPO + idx * ED_LINHA_PITCH;
  cab = ED_TOPO + base * ED_LINHA_PITCH + 16 + 34 + 16;
  if (idx < base + editorNPastas * 3)
    return cab + ((idx - base) / 3) * ED_CARD_PITCH;
  return cab + editorNPastas * ED_CARD_PITCH +
         (idx - base - editorNPastas * 3) * ED_LINHA_PITCH;
}
static void ed_garantir_visivel(void) {
  float t = ed_top(editorFocus), visTop = ED_TOPO, visBot = NV_TELA_H;
  if (t - editorScroll < visTop) editorScroll = t - visTop;
  else if (t + ED_LINHA_H - editorScroll > visBot) editorScroll = t + ED_LINHA_H - visBot;
  if (editorScroll < 0) editorScroll = 0;
}
static void ed_fechar(void) {
  editorMode = 0; editorNovo = 0; editorFocus = 0; editorDlg = EDLG_NENHUM;
  editorDlgFoco = 0; pickMode = 0; pickFocus = 0; editorReordena = -1;
  editorScroll = 0; pickScroll = 0;
}
static void ed_preencher_pastas(int grupo) {
  static int ix[COL_MAX];
  int n = grupo >= 0 ? col_grupo_chave(keys[grupo], ix, COL_MAX) : 0, i;
  editorNPastas = 0; editorNPastasOrig = 0;
  for (i = 0; i < n && editorNPastas < ED_PASTAS_MAX; i++) {
    const ColFolder *f = col_folder(ix[i]);
    EdPasta *e;
    if (!f) continue;
    e = &editorPastas[editorNPastas++];
    memset(e, 0, sizeof *e);
    snprintf(e->id, sizeof e->id, "%s", f->id);
    snprintf(e->titulo, sizeof e->titulo, "%s", f->title);
    e->fonteIdx = ix[i]; e->nFontes = f->nSources; e->adicionada = 0;
  }
  editorNPastasOrig = editorNPastas;
  for (i = 0; i < editorNPastasOrig; i++)
    snprintf(editorPastasOrig[i], sizeof editorPastasOrig[i], "%s", editorPastas[i].id);
}
static void abrirEditor(void) {
  const char *chave = grupoIdFoco();
  int i;
  if (!chave[0]) return;
  build();   // current titles[] after any sync
  if (focus < 0 || focus >= ngroups) return;
  snprintf(editorKey, sizeof editorKey, "%s", grupoIds[focus]);
  if (!editorKey[0]) return;
  snprintf(editorBuf, sizeof editorBuf, "%s", titles[focus]);
  editorForma = col_forma_local(editorKey);
  if (editorForma < 0) editorForma = col_grupo_forma_chave(keys[focus]);
  editorPin = col_local_pin(editorKey);
  ed_preencher_pastas(focus);
  editorTituloOriginal[0] = 0;
  for (i = 0; i < editorNPastas; i++) {
    const ColFolder *f = col_folder(editorPastas[i].fonteIdx);
    if (f) {
      snprintf(editorTituloOriginal, sizeof editorTituloOriginal, "%s", f->group[0] ? f->group : titles[focus]);
      break;
    }
  }
  if (!editorTituloOriginal[0]) snprintf(editorTituloOriginal, sizeof editorTituloOriginal, "%s", titles[focus]);
  editorGlow = 1; editorView = 0; editorShowAll = 1; editorBackdrop[0] = 0;
  if (!col_local_disp(editorKey, editorBackdrop, sizeof editorBackdrop, &editorGlow, &editorView, &editorShowAll)) {
    for (i = 0; i < editorNPastas; i++) {
      const ColFolder *f = col_folder(editorPastas[i].fonteIdx);
      if (f && f->groupBackdrop[0]) { snprintf(editorBackdrop, sizeof editorBackdrop, "%s", f->groupBackdrop); break; }
    }
  }
  editorUsarOriginal = 0;
  editorNovo = 0;
  editorFocus = 0;
  editorScroll = 0; editorDlg = EDLG_NENHUM; pickMode = 0; editorReordena = -1;
  editorHashInicial = ed_hash();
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
  editorBackdrop[0] = 0;
  editorForma = COL_FORMA_POSTER;
  editorPin = 0; editorGlow = 1; editorView = 0; editorShowAll = 1;
  editorUsarOriginal = 0; editorTituloOriginal[0] = 0;
  editorNPastas = 0; editorNPastasOrig = 0;
  editorNovo = 1;
  editorFocus = 0;
  editorScroll = 0; editorDlg = EDLG_NENHUM; pickMode = 0; editorReordena = -1;
  editorHashInicial = ed_hash();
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
static void abrirTecladoCampo(int campo) {
  /* Letters in both cases, digits, space and the punctuation names/URLs
     actually use. The shared modal turns the two cases into layers. */
  editorCampo = campo;
  if (campo == 1) {
    teclado_abrir_com("Backdrop Image", "Backdrop image URL (optional)",
                      (int)sizeof editorBackdrop - 1,
                      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-_~?=&%#",
                      editorBackdrop);
  } else {
    teclado_abrir_com("Collection name", "Enter a display name for this collection",
                      COL_NOME_MAX - 1,
                      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-_&'!?()",
                      editorBuf);
  }
  teclado_tipo(TECLADO_TIPO_TEXTO);
  teclado_permitir_vazio(0);
}
/* The shared keyboard closes on its own OK. Poll its result here and in the
   draw loop: app.c has no colecoesui_atualizar() call, and the .tpk IME can
   close without a following SDL key event. Focus returns to the text row
   (the official text dialog re-renders with focusKey still on the field). */
static void lerTecladoEditor(void) {
  int r;
  if (!editorMode) return;
  r = teclado_resultado();
  if (r == TECLADO_PRONTO) {
    if (editorCampo == 1) {
      snprintf(editorBackdrop, sizeof editorBackdrop, "%s", teclado_texto());
    } else {
      snprintf(editorBuf, sizeof editorBuf, "%s", teclado_texto());
      editorUsarOriginal = 0;
    }
  }
  if (r == TECLADO_PRONTO || r == TECLADO_CANCELOU)
    editorFocus = editorCampo == 1 ? 1 : 0;
}
static void cicloViewEditor(int delta) {
  editorView = (editorView + delta + 3) % 3;
  if (editorView != 0 && ed_resolve(editorFocus, NULL) == EDK_FORMA && editorFocus > 5)
    editorFocus = 4;   // a linha Show "All" Tab sumiu: volta ao View Mode
}
static int ed_pasta_no_draft(const char *id) {
  int i;
  for (i = 0; i < editorNPastas; i++) if (!strcmp(editorPastas[i].id, id)) return 1;
  return 0;
}
/* Add Folder abre a lista de pastas do snapshot que ainda nao estao no draft;
   OK copia a escolhida para o draft (a copia so e gravada no Save). */
static void abrirPickPasta(void) {
  int i;
  nPick = 0;
  for (i = 0; i < col_n() && nPick < COL_MAX; i++) {
    const ColFolder *f = col_folder(i);
    int j, dup = 0;
    if (!f || !f->id[0]) continue;
    for (j = 0; j < editorNPastas; j++)
      if (editorPastas[j].fonteIdx == i) { dup = 1; break; }
    if (!dup) pickList[nPick++] = i;
  }
  pickMode = 1; pickFocus = 0; pickScroll = 0;
}
static void confirmarPickPasta(void) {
  const ColFolder *f;
  EdPasta *e;
  if (pickFocus < 0 || pickFocus >= nPick) { pickMode = 0; return; }
  f = col_folder(pickList[pickFocus]);
  if (!f || editorNPastas >= ED_PASTAS_MAX) { pickMode = 0; return; }
  e = &editorPastas[editorNPastas++];
  memset(e, 0, sizeof *e);
  snprintf(e->id, sizeof e->id, "%s", f->id);
  snprintf(e->titulo, sizeof e->titulo, "%s", f->title[0] ? f->title : "Untitled");
  e->fonteIdx = pickList[pickFocus]; e->nFontes = f->nSources; e->adicionada = 1;
  pickMode = 0;
  editorFocus = ed_base_pastas() + (editorNPastas - 1) * 3;   // foco no cartao novo
  ed_garantir_visivel();
}
static void salvarEditor(void) {
  static unsigned seqAdd;
  char chaveSnap[COLECOESUI_KEY_SIZE];
  int i, j, salvoNovo = editorNovo;
  if (!ed_pode_salvar()) return;   // Save desabilitado no oficial: OK nao faz nada
  if (editorNovo) {
    if (!col_local_criar(editorKey, editorBuf)) { editorFocus = 0; return; }
  } else if (editorUsarOriginal) {
    if (col_local_tem(editorKey)) col_local_renomear(editorKey, editorTituloOriginal);
    else col_nome_restaurar(editorKey);
  } else if (col_local_tem(editorKey)) {
    if (!col_local_renomear(editorKey, editorBuf)) { editorFocus = 0; return; }
  } else if (!col_nome_editar(editorKey, editorBuf)) { editorFocus = 0; return; }
  /* Pastas originais removidas do draft ganham a lapide local. */
  for (i = 0; i < editorNPastasOrig; i++)
    if (!ed_pasta_no_draft(editorPastasOrig[i]))
      col_local_pasta_remover(editorKey, editorPastasOrig[i]);
  /* Pastas acrescentadas entram como copia local, com id unico neste grupo. */
  for (i = 0; i < editorNPastas; i++) {
    ColFolder copia;
    const ColFolder *fonte;
    char novoId[96];
    if (!editorPastas[i].adicionada) continue;
    fonte = col_folder(editorPastas[i].fonteIdx);
    if (!fonte) continue;
    copia = *fonte;
    snprintf(copia.groupId, sizeof copia.groupId, "%s", editorKey);
    snprintf(copia.group, sizeof copia.group, "%s", editorBuf);
    snprintf(novoId, sizeof novoId, "%s", fonte->id);
    for (j = 0; j < 1000; j++) {
      const ColFolder *ex = NULL;
      int k, n = col_n();
      for (k = 0; k < n; k++) {
        const ColFolder *g = col_folder(k);
        if (g && !strcmp(g->groupId, editorKey) && !strcmp(g->id, novoId)) { ex = g; break; }
      }
      if (!ex) break;
      snprintf(novoId, sizeof novoId, "%s-local%lu-%u", fonte->id,
               (unsigned long)SDL_GetTicks(), ++seqAdd);
    }
    snprintf(copia.id, sizeof copia.id, "%s", novoId);
    if (col_local_pasta_adicionar(&copia))
      snprintf(editorPastas[i].id, sizeof editorPastas[i].id, "%s", novoId);
  }
  /* Ordem do draft: move cada pasta ate a posicao dela, um passo por vez. */
  snprintf(chaveSnap, sizeof chaveSnap, "collection_%s", editorKey);
  for (i = 0; i < editorNPastas; i++) {
    int pos = i, tent;
    for (tent = 0; tent < 4 + editorNPastas * 2; tent++) {
      static int ix[COL_MAX];
      int n = col_grupo_chave(chaveSnap, ix, COL_MAX), p = -1;
      for (j = 0; j < n; j++) {
        const ColFolder *g = col_folder(ix[j]);
        if (g && !strcmp(g->id, editorPastas[i].id)) { p = j; break; }
      }
      if (p < 0 || p <= pos) break;
      if (!col_local_mover_pasta(editorKey, editorPastas[i].id, -1)) break;
    }
  }
  col_forma_local_definir(editorKey, editorForma);   // formato do bloco (25)
  col_local_pin_definir(editorKey, editorPin);       // pin local (25)
  col_local_disp_definir(editorKey, editorBackdrop, editorGlow, editorView, editorShowAll);
  ed_fechar();
  build();
  focusOnNew = 0;
  focus = 0;   // fallback: nunca deixar o cursor num cartao arbitrario pos-rebuild
  for (i = 0; i < ngroups; i++)
    if (!strcmp(grupoIds[i], editorKey) || (salvoNovo && !strcmp(keys[i], chaveSnap))) { focus = i; break; }
  keepVisible(focus, ngroups);
  actionSel = ACAO_REORDER;
}
/* Cancelar/sair do editor: com mudancas, o dialogo oficial de nao-salvo
   (Save primeiro quando da para salvar; senao so Cancel = descartar). */
static void pedirSaidaEditor(void) {
  if (editorDlg) { editorDlg = EDLG_NENHUM; return; }
  if (pickMode) {
    pickMode = 0;
    editorFocus = ed_base_pastas() + editorNPastas * 3;   // volta ao Add Folder
    ed_garantir_visivel();
    return;
  }
  if (editorReordena >= 0) {
    int mv = editorReordena;
    memcpy(editorPastas, editorPastasSalvo, sizeof editorPastas);
    editorNPastas = editorNPastasReord;
    editorReordena = -1;
    editorFocus = ed_base_pastas() + mv * 3;
    ed_garantir_visivel();
    return;
  }
  if (ed_sujo()) { editorDlg = EDLG_SALVAR; editorDlgFoco = 0; return; }
  ed_fechar();
}
static void apagarPastaDoDraft(int idx) {
  int i;
  if (idx < 0 || idx >= editorNPastas) return;
  for (i = idx + 1; i < editorNPastas; i++) editorPastas[i - 1] = editorPastas[i];
  editorNPastas--;
  editorDlg = EDLG_NENHUM;
  editorFocus = ed_base_pastas() + editorNPastas * 3;   // oficial: foco no Add Folder
  ed_garantir_visivel();
}
/* Editar uma pasta do draft: sai para a experiencia nativa da pasta
   (vertudo direto, ou o seletor de pastas da colecao quando sao varias). */
static void abrirPastaDoEditor(int entry) {
  const ColFolder *f;
  int i, idx = -1;
  if (entry < 0 || entry >= editorNPastas) return;
  f = col_folder(editorPastas[entry].fonteIdx);
  if (!f) return;
  build();
  for (i = 0; i < ngroups; i++) if (!strcmp(grupoIds[i], editorKey)) { idx = i; break; }
  ed_fechar();
  if (idx < 0 || editorPastas[entry].adicionada) { vertudo_colecao(f); return; }
  nFolders = col_grupo_chave(keys[idx], folders, COL_MAX);
  focus = idx;
  if (nFolders <= 1) {
    if (f) vertudo_colecao(f);
  } else {
    folderMode = 1; folderFocus = 0; scrollY = 0;
    for (i = 0; i < nFolders; i++) if (folders[i] == editorPastas[entry].fonteIdx) { folderFocus = i; break; }
  }
}
static void moverPastaDraft(int delta) {
  int j = editorReordena + delta;
  EdPasta t;
  if (editorReordena < 0 || j < 0 || j >= editorNPastas) return;
  t = editorPastas[editorReordena];
  editorPastas[editorReordena] = editorPastas[j];
  editorPastas[j] = t;
  editorReordena = j;
  editorFocus = ed_base_pastas() + j * 3;
  ed_garantir_visivel();
}
void colecoesui_evento(const SDL_Event *e) {
  if (!opened || e->type != SDL_KEYDOWN) return;
  lerTecladoEditor();
  if (editorMode) {
    int pastaIdx = -1, kind;
    if (teclado_aberto()) { teclado_evento(e); return; }
    /* Dialogo do editor (nao-salvo / apagar pasta): botoes em sequencia. */
    if (editorDlg) {
      int nBotoes = (editorDlg == EDLG_SALVAR && !ed_pode_salvar()) ? 1 : 2;
      switch (e->key.keysym.sym) {
        case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
          editorDlg = EDLG_NENHUM; break;
        case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT:
          if (nBotoes > 1) editorDlgFoco = editorDlgFoco ? 0 : 1;
          break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
          if (e->key.repeat) break;
          if (editorDlg == EDLG_APAGAR_PASTA) {
            if (!editorDlgFoco) apagarPastaDoDraft(editorDlgPasta);
            else editorDlg = EDLG_NENHUM;
          } else if (!editorDlgFoco && ed_pode_salvar()) {
            editorDlg = EDLG_NENHUM;
            salvarEditor();
          } else {
            ed_fechar();   // Cancel do dialogo nao-salvo descarta (key "discard")
          }
          break;
        default: break;
      }
      return;
    }
    /* Seletor do Add Folder: lista de pastas do snapshot. */
    if (pickMode) {
      switch (e->key.keysym.sym) {
        case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
          pedirSaidaEditor(); break;
        case SDLK_UP: if (pickFocus > 0) pickFocus--; break;
        case SDLK_DOWN: if (pickFocus + 1 < nPick) pickFocus++; break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
          if (!e->key.repeat) confirmarPickPasta();
          break;
        default: break;
      }
      return;
    }
    /* Reorder de pasta no draft: Up/Down movem, OK termina, Back cancela. */
    if (editorReordena >= 0) {
      switch (e->key.keysym.sym) {
        case SDLK_UP: moverPastaDraft(-1); break;
        case SDLK_DOWN: moverPastaDraft(1); break;
        case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
          pedirSaidaEditor(); break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
          if (!e->key.repeat) { editorReordena = -1; ed_garantir_visivel(); }
          break;
        default: break;
      }
      return;
    }
    kind = ed_resolve(editorFocus, &pastaIdx);
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        pedirSaidaEditor(); break;
      case SDLK_UP:
        if (editorFocus > 0) { editorFocus--; ed_garantir_visivel(); }
        break;
      case SDLK_DOWN:
        if (editorFocus + 1 < ed_total()) { editorFocus++; ed_garantir_visivel(); }
        break;
      case SDLK_LEFT:
        if (kind == EDK_FORMA) cicloFormaEditor(-1);
        else if (kind == EDK_PIN) editorPin = !editorPin;
        else if (kind == EDK_GLOW) editorGlow = !editorGlow;
        else if (kind == EDK_SHOWALL) editorShowAll = !editorShowAll;
        else if (kind == EDK_VIEW) cicloViewEditor(-1);
        else if (editorFocus > 0) { editorFocus--; ed_garantir_visivel(); }
        break;
      case SDLK_RIGHT:
        if (kind == EDK_FORMA) cicloFormaEditor(1);
        else if (kind == EDK_PIN) editorPin = !editorPin;
        else if (kind == EDK_GLOW) editorGlow = !editorGlow;
        else if (kind == EDK_SHOWALL) editorShowAll = !editorShowAll;
        else if (kind == EDK_VIEW) cicloViewEditor(1);
        else if (editorFocus + 1 < ed_total()) { editorFocus++; ed_garantir_visivel(); }
        break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        switch (kind) {
          case EDK_TITULO: abrirTecladoCampo(0); break;
          case EDK_BACKDROP: abrirTecladoCampo(1); break;
          case EDK_PIN: editorPin = !editorPin; break;
          case EDK_GLOW: editorGlow = !editorGlow; break;
          case EDK_SHOWALL: editorShowAll = !editorShowAll; break;
          case EDK_VIEW: cicloViewEditor(1); break;
          case EDK_FORMA: cicloFormaEditor(1); break;
          case EDK_ORIGINAL:
            /* Draft: volta ao titulo do snapshot; a lapide so grava no Save. */
            editorUsarOriginal = 1;
            if (editorTituloOriginal[0]) snprintf(editorBuf, sizeof editorBuf, "%s", editorTituloOriginal);
            break;
          case EDK_REORDER:
            memcpy(editorPastasSalvo, editorPastas, sizeof editorPastas);
            editorNPastasReord = editorNPastas;
            editorReordena = pastaIdx;
            ed_garantir_visivel();
            break;
          case EDK_EDIT: abrirPastaDoEditor(pastaIdx); break;
          case EDK_DELETE:
            editorDlg = EDLG_APAGAR_PASTA; editorDlgPasta = pastaIdx; editorDlgFoco = 0;
            break;
          case EDK_ADD: abrirPickPasta(); break;
          case EDK_SAVE: salvarEditor(); break;
          case EDK_BACK: pedirSaidaEditor(); break;
          default: break;
        }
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

static void desenharDialogoEditor(void);
static void ed_chevron(float cx, float cy) {
  traco(cx - 6, cy - 10, cx + 6, cy, 3.0f, C_SEC, C_SEC, C_SEC);
  traco(cx + 6, cy, cx - 6, cy + 10, 3.0f, C_SEC, C_SEC, C_SEC);
}
static void ed_linha_fundo(float x, float y, float w, int focado) {
  float bg = focado ? C_FOCUS : C_CARD;
  gfx_cor((GfxRect){x, y, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, bg, bg, bg, 1);
  if (focado) gfx_anel((GfxRect){x, y, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
}
static void ed_rotulo(float x, float y, const char *s) {
  TxtLinha t = txt_linha(TXT_V2_SEG, s, 255, 255, 255, 255);
  txt_desenhar_alpha(t, x + 32, y + 23, 1);
}
static void ed_valor(float x, float y, const char *s, int placeholder) {
  int c = placeholder ? 140 : 179;
  TxtLinha t = txt_linha(TXT_V2_24, s, c, c, c, 255);
  txt_desenhar_alpha(t, x + 32, y + 62, 1);
}
static void ed_switch(float x, float y, float w, int ligado) {
  float sw = 72, sh = 40, sx = x + w - 32 - sw, sy = y + (ED_LINHA_H - sh) * .5f;
  float r, g, b;
  TxtLinha t;
  if (ligado) { r = .125f; g = .271f; b = .400f; }        /* rgba(30,136,229,.35) sobre o cartao, medido */
  else { r = g = b = .235f; }                              /* branco .12 sobre o cartao, medido */
  gfx_cor((GfxRect){sx, sy, sw, sh}, .5f, r, g, b, 1);
  t = txt_linha(TXT_V2_18, ligado ? "On" : "Off", ligado ? 245 : 179, ligado ? 245 : 179, ligado ? 245 : 179, 255);
  txt_desenhar_alpha(t, sx + (sw - t.w) * .5f, sy + (sh - t.h) * .5f, 1);
}
/* Form row (components-63 .collections-form-row): 120 tall, radius 20,
   padding 24/32, label 26/600 over a 22px value or 20px description. */
static void ed_linha_texto(float x, float y, float w, int focado, const char *rotulo, const char *valor, const char *placeholder) {
  ed_linha_fundo(x, y, w, focado);
  ed_rotulo(x, y, rotulo);
  ed_valor(x, y, valor && valor[0] ? valor : placeholder, !(valor && valor[0]));
  ed_chevron(x + w - 48, y + ED_LINHA_H * .5f);
}
static void ed_linha_switch(float x, float y, float w, int focado, const char *rotulo, const char *desc, int ligado) {
  ed_linha_fundo(x, y, w, focado);
  ed_rotulo(x, y, rotulo);
  if (desc && desc[0]) {
    TxtLinha t = txt_linha(TXT_V2_18, desc, 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 32, y + 66, 1);
  }
  ed_switch(x, y, w, ligado);
}
static void ed_linha_botao(float x, float y, float w, int focado, const char *rotulo) {
  ed_linha_fundo(x, y, w, focado);
  { TxtLinha t = txt_linha(TXT_V2_SEG, rotulo, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + 32, y + (ED_LINHA_H - t.h) * .5f, 1); }
  ed_chevron(x + w - 48, y + ED_LINHA_H * .5f);
}
static void desenharEditor(Uint32 agora, float dt) {
  float x = 96, y = 48, w = NV_TELA_W - 208;   /* borda direita 1808 medida na captura */
  float cy;
  int idx = 0, i, pastaIdx = -1, kind;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, editorNovo ? "New Collection" : "Edit Collection", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  { TxtLinha t = txt_linha(TXT_V2_28, "Display", 179, 179, 179, 255); txt_desenhar_alpha(t, x, y + 88, 1); }
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - editorScroll;
#define ED_FOC(k) (editorFocus == idx && ed_resolve(idx, &pastaIdx) == (k))
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_TITULO), "Row Title", editorBuf, "Collection name"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_BACKDROP), "Backdrop Image", editorBackdrop, "Backdrop image URL (optional)"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_switch(x, cy, w, ED_FOC(EDK_PIN), "Pin Above Catalogs",
                  "Show this collection above all regular home catalogs. Multiple pinned collections follow collection creation order.", editorPin); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_switch(x, cy, w, ED_FOC(EDK_GLOW), "Focus Glow",
                  "Use the native TV glow on this collection's home-screen custom catalog cards", editorGlow); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_VIEW), "View Mode", VIEW_NOMES[editorView], ""); cy += ED_LINHA_PITCH; idx++;
  if (editorView == 0) {
    kind = ed_resolve(idx, &pastaIdx);
    ed_linha_switch(x, cy, w, ED_FOC(EDK_SHOWALL), "Show \"All\" Tab", "Combine all catalogs into one tab", editorShowAll); cy += ED_LINHA_PITCH; idx++;
  }
  /* Linha nativa (override de forma por colecao): apos as linhas oficiais. */
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_FORMA), "Tile Shape", formaNomeEditor(editorForma), ""); cy += ED_LINHA_PITCH; idx++;
  if (ed_tem_original()) {
    kind = ed_resolve(idx, &pastaIdx);
    ed_linha_texto(x, cy, w, ED_FOC(EDK_ORIGINAL), "Use original name",
                   editorUsarOriginal ? editorTituloOriginal : "Renamed on this TV", ""); cy += ED_LINHA_PITCH; idx++;
  }
  cy += 16;
  { /* .collections-form-section: "Folders" + contador a direita */
    TxtLinha t = txt_linha(TXT_V2_SEG, "Folders", 255, 255, 255, 255);
    char meta[64];
    TxtLinha m;
    snprintf(meta, sizeof meta, "%d items", editorNPastas);
    txt_desenhar_alpha(t, x, cy + 4, 1);
    m = txt_linha(TXT_V2_18, meta, 140, 140, 140, 255);
    txt_desenhar_alpha(m, x + w - m.w, cy + 10, 1);
  }
  cy += 34 + 16;
  for (i = 0; i < editorNPastas; i++) {
    char sub[64];
    int baseF = ed_base_pastas() + i * 3;
    int focReorder = editorFocus == baseF && editorReordena < 0;
    int focEdit = editorFocus == baseF + 1;
    int focDelete = editorFocus == baseF + 2;
    gfx_cor((GfxRect){x, cy, w, ED_CARD_H}, 20.0f / ED_CARD_H, C_CARD, C_CARD, C_CARD, 1);
    { TxtLinha t = txt_linha(TXT_V2_SEG, editorPastas[i].titulo, 255, 255, 255, 255); txt_desenhar_alpha(t, x + 32, cy + 20, 1); }
    snprintf(sub, sizeof sub, "%d source(s)", editorPastas[i].nFontes);
    { TxtLinha t = txt_linha(TXT_V2_18, sub, 179, 179, 179, 255); txt_desenhar_alpha(t, x + 32, cy + 54, 1); }
    { float rightEdge = x + w - 24, by = cy + (ED_CARD_H - 80) * .5f;
      if (editorReordena >= 0) {
        if (i == editorReordena) {
          TxtLinha t = txt_linha(TXT_V2_28, "Done", 245, 245, 245, 255);
          float bw2 = 24 + 36 + 10 + t.w + 24, bx2 = rightEdge - bw2;
          gfx_cor((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, C_FOCUS, C_FOCUS, C_FOCUS, 1);
          gfx_anel((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
          gfx_icone((GfxRect){bx2 + 24, by + 22, 36, 36}, "aj_check", .961f, .961f, .961f, 1.0f);
          txt_desenhar_alpha(t, bx2 + 24 + 36 + 10, by + (80 - t.h) * .5f, 1);
        }
      } else {
        botaoAcao(rightEdge - 288, by, ACAO_REORDER, focReorder);
        botaoAcao(rightEdge - 188, by, ACAO_EDIT, focEdit);
        botaoAcao(rightEdge - 88, by, ACAO_DELETE, focDelete);
      } }
    cy += ED_CARD_PITCH; idx += 3;
  }
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_botao(x, cy, w, ED_FOC(EDK_ADD), "Add Folder"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  { /* .collections-save-row: centro, azul .25; desabilitado com opacidade .4 */
    int focado = ED_FOC(EDK_SAVE), pode = ed_pode_salvar();
    float r, g, b;
    TxtLinha t = txt_linha(TXT_V2_SEG, "Save", focado ? 245 : 200, focado ? 245 : 200, focado ? 245 : 200, 255);
    if (focado) { r = g = b = C_FOCUS; }
    else if (pode) { r = .068f; g = .171f; b = .262f; }
    else { r = .048f; g = .089f; b = .135f; }
    gfx_cor((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, r, g, b, 1);
    if (focado) gfx_anel((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
    txt_desenhar_alpha(t, x + (w - t.w) * .5f, cy + (ED_LINHA_H - t.h) * .5f, 1);
  }
  cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_botao(x, cy, w, ED_FOC(EDK_BACK), "Back");
#undef ED_FOC
  gfx_sem_recorte();
  if (teclado_aberto()) { teclado_atualizar(dt, agora); teclado_desenhar(agora); }
  if (editorDlg) desenharDialogoEditor();
  (void)kind;
}
/* Seletor do Add Folder: pastas do snapshot fora do draft, uma por linha. */
static void desenharPickPasta(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int i;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, "Add Folder", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  { TxtLinha t = txt_linha(TXT_V2_28, "Folders", 179, 179, 179, 255); txt_desenhar_alpha(t, x, y + 88, 1); }
  { float t = ED_TOPO + pickFocus * ED_LINHA_PITCH;
    if (t - pickScroll < ED_TOPO) pickScroll = t - ED_TOPO;
    else if (t + ED_LINHA_H - pickScroll > NV_TELA_H) pickScroll = t + ED_LINHA_H - NV_TELA_H;
    if (pickScroll < 0) pickScroll = 0; }
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - pickScroll;
  if (!nPick) {
    TxtLinha t = txt_linha(TXT_V2_28, "No folders available", 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, cy + 8, 1);
  }
  for (i = 0; i < nPick; i++) {
    const ColFolder *f = col_folder(pickList[i]);
    char sub[256];
    if (!f) continue;
    snprintf(sub, sizeof sub, "%d source(s) · %s", f->nSources, f->group[0] ? f->group : f->groupId);
    ed_linha_texto(x, cy, w, i == pickFocus, f->title[0] ? f->title : "Untitled", sub, "");
    cy += ED_LINHA_PITCH;
  }
  gfx_sem_recorte();
  (void)y;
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
/* NuvioDialog generico: scrim .84, painel vw% radius 32 padding 48 bg
   #1a1a1a, titulo 40, subtitulo 28 #b3b3b3 com wrap, botoes pill 80 altos
   gap 32. Botoes: focado branco/texto escuro; o primeiro, se danger e nao
   focado, usa o vermelho-escuro do oficial. */
static void desenharCaixaDialogo(const char *titulo, const char *sub,
                                 const char *b1, const char *b2, int foco,
                                 float vw, int dangerFirst) {
  float pw = NV_TELA_W * vw, px = (NV_TELA_W - pw) * .5f;
  float pad = 48, cw = pw - 2 * pad;
  int linhas = 1, nb = b2 ? 2 : 1, k;
  float ph, py, ty, sy;
  { const char *p = sub; float larg = 0;
    while (*p) {
      const char *q = p; char pal[64]; int n = 0;
      while (*q && *q != ' ' && n < 63) pal[n++] = *q++;
      pal[n] = 0;
      float pw2 = txt_largura(TXT_V2_28, pal) + (larg > 0 ? txt_largura(TXT_V2_28, " ") : 0);
      if (larg > 0 && larg + pw2 > cw) { linhas++; larg = pw2; }
      else larg += pw2;
      p = *q == ' ' ? q + 1 : q;
    } }
  ph = pad + 48 + 16 + linhas * 40 + 32 + 80 + (nb > 1 ? 32 + 80 : 0) + pad;
  py = (NV_TELA_H - ph) * .5f;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0.0f, 0, 0, 0, .84f);
  gfx_cor((GfxRect){px, py, pw, ph}, 32.0f / ph, .102f, .102f, .102f, 1.0f);
  gfx_anel((GfxRect){px, py, pw, ph}, 32.0f / ph, 2, 1, 1, 1, .06f);
  ty = py + pad;
  { TxtLinha t = txt_linha(TXT_V2_INSP, titulo, 255, 255, 255, 255); txt_desenhar_alpha(t, px + pad, ty, 1); }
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
  { float by = sy + linhas * 40 + 32;
    for (k = 0; k < nb; k++) {
      int foc = foco == k;
      float bg = foc ? 1.0f : .141f;
      float br = bg, bg2 = bg, bb = bg;
      int tr = foc ? 18 : 255;
      if (!foc && k == 0 && dangerFirst) { br = .29f; bg2 = .137f; bb = .137f; }
      gfx_cor((GfxRect){px + pad, by, cw, 80}, .5f, br, bg2, bb, 1.0f);
      { TxtLinha t = txt_linha(TXT_V2_28, k == 0 ? b1 : b2, tr, tr, tr, 255);
        txt_desenhar_alpha(t, px + pad + 32, by + (80 - t.h) * .5f, 1); }
      by += 80 + 32;
    } }
}
static void desenharDialogoApagar(void) {
  char sub[256];
  snprintf(sub, sizeof sub, "This will permanently delete \"%s\". This cannot be undone.", deleteTitulo);
  desenharCaixaDialogo("Delete Collection?", sub, "Delete", "Cancel", deleteFocus, .42f, 1);
}
/* Dialogos do editor (#25): o de nao-salvo segue openUnsavedDialog do
   oficial (46vw; Save primeiro quando da para salvar, senao so Cancel para
   descartar, com o subtitulo dizendo o que falta). */
static void desenharDialogoEditor(void) {
  if (editorDlg == EDLG_APAGAR_PASTA) {
    char sub[256];
    const char *tit = editorDlgPasta >= 0 && editorDlgPasta < editorNPastas ? editorPastas[editorDlgPasta].titulo : "";
    snprintf(sub, sizeof sub, "This will permanently delete \"%s\".", tit[0] ? tit : "Untitled");
    desenharCaixaDialogo("Delete Folder?", sub, "Delete", "Cancel", editorDlgFoco, .42f, 1);
    return;
  }
  if (ed_pode_salvar()) {
    desenharCaixaDialogo("Save changes?", "You have unsaved changes to this collection.",
                         "Save", "Cancel", editorDlgFoco, .46f, 0);
  } else {
    int faltaTitulo = !ed_texto_tem(editorBuf), faltaPasta = editorNPastas == 0;
    const char *sub = faltaTitulo && faltaPasta
        ? "Enter a title and add at least one folder to save this collection."
        : faltaTitulo ? "Enter a collection title to save your changes."
                      : "Add at least one folder to save this collection.";
    desenharCaixaDialogo("Unsaved changes", sub, "Cancel", NULL, 0, .46f, 0);
  }
}


void colecoesui_desenhar(Uint32 agora) {
  int i; float x=96, y=48, w=NV_TELA_W-208;   /* borda direita 1808 medida na captura */
  static Uint32 ultimoQuadro;
  float dt = ultimoQuadro ? (float)(agora - ultimoQuadro) / 1000.0f : 0.0f;
  ultimoQuadro = agora;
  if (dt < 0.0f || dt > 0.25f) dt = 0.0f;
  build();
  lerTecladoEditor();
  if (editorMode) { if (pickMode) desenharPickPasta(); else desenharEditor(agora, dt); return; }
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
