// Collections route, backed by the synchronized native collection snapshot.
// Visual measurements follow collectionsScreen.js and components-63.css.
//
// MANAGEMENT SLICE (checkpoint 25): the native store has no account write, so
// the supported edits are LOCAL per collection, persisted in the active
// profile: display name (colecoes.c col_nome_*), tile shape
// (col_forma_local_*), pin-to-top (col_local_pin_*) and delete/restore
// (col_local_apagar/restaurar). OK still opens the folders; LEFT/RIGHT on a
// row selects Rename / Use original / Delete, the card actions beside each
// collection. Account fields with no local store (artwork URLs, sources,
// new collection/folder, focus glow) stay recorded gaps in PARITY-PLAN.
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
#define LIST_TOP 212.0f
#define LIST_BOTTOM (NV_TELA_H-64.0f)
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
/* Card actions, in the order the official card shows them: open, rename, the
   local rollback ("Use original") that removes this profile's override, and
   the local delete (col_local_apagar: tombstone on this TV, never the
   account). actionSel is a POSITION; acaoIdPos() maps it to an id because
   "Use original" only exists while an override is present. */
enum { ACAO_ABRIR = 0, ACAO_RENOMEAR, ACAO_ORIGINAL, ACAO_APAGAR, ACAO_N };
static int actionSel;
/* Delete confirmation: the first OK arms it ("Delete?" on the card), a second
   OK on the same collection executes; moving focus/selection disarms. */
static int apagarArmado;
static char apagarChave[COL_NOME_MAX];
/* Name editor. `editorKey` is the collection groupId, the same identity the
   store uses, so a sync that rebuilds the snapshot keeps the edit on the same
   collection. */
static int editorMode, editorFocus, editorForma, editorPin;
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
  ngroups = 0;
  for (i = 0; i < n && ngroups < COL_MAX; i++) {
    const ColFolder *f = col_folder(i); char key[COLECOESUI_KEY_SIZE]; int j;
    if (!f) continue;
    col_chave_pasta(f, key, sizeof key);
    for (j = 0; j < ngroups; j++) if (!strcmp(keys[j], key)) break;
    if (j == ngroups) {
      snprintf(keys[j], sizeof keys[j], "%s", key);
      snprintf(titles[j], sizeof titles[j], "%s", f->group[0] ? f->group : f->groupId[0] ? f->groupId : "Collection");
      groups[j] = i; ngroups++;
    }
  }
  /* Pinned collections first (local pin flag), stable within each part. The
     focused-key restore below runs after this, so focus follows its card. */
  if (ngroups > 1) {
    int *ordem = malloc(sizeof(int) * (size_t)ngroups);
    char (*tempKeys)[COLECOESUI_KEY_SIZE] = malloc(sizeof keys[0] * (size_t)ngroups);
    char (*tempTitles)[128] = malloc(sizeof titles[0] * (size_t)ngroups);
    int *tempGroups = malloc(sizeof groups[0] * (size_t)ngroups);
    if (ordem && tempKeys && tempTitles && tempGroups) {
      int m = 0, pass, j;
      for (pass = 0; pass < 2; pass++)
        for (i = 0; i < ngroups; i++) {
          const ColFolder *f = col_folder(groups[i]);
          int pin = f && f->groupId[0] && col_local_pin(f->groupId);
          if (pin == (pass == 0)) ordem[m++] = i;
        }
      for (j = 0; j < m; j++) {
        memcpy(tempKeys[j], keys[ordem[j]], sizeof keys[0]);
        memcpy(tempTitles[j], titles[ordem[j]], sizeof titles[0]);
        tempGroups[j] = groups[ordem[j]];
      }
      memcpy(keys, tempKeys, sizeof keys[0] * (size_t)ngroups);
      memcpy(titles, tempTitles, sizeof titles[0] * (size_t)ngroups);
      memcpy(groups, tempGroups, sizeof groups[0] * (size_t)ngroups);
    }
    free(ordem); free(tempKeys); free(tempTitles); free(tempGroups);
  }
  if (focusedKey[0]) {
    for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], focusedKey)) { focus = i; break; }
  }
  if (ngroups && focus >= ngroups) focus = ngroups - 1;
  collectionRevision = revision;
  snapshotReady = 1;
}

int colecoesui_iniciar(void) {
  opened=1; leave=0; folderMode=0; folderFocus=0;
  editorMode=0; editorFocus=0; actionSel=ACAO_ABRIR;
  apagarArmado=0; apagarChave[0]=0;
  build();
  keepVisible(focus,ngroups);
  return 1;
}
int colecoesui_quer_sair(void) { return leave; }
int colecoesui_grupos_n(void) { build(); return ngroups; }
int colecoesui_foco(void) { return focus; }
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
   (the account editor always sends an id; a package row without one is
   read-only because a local name keyed by the title would move with the edit). */
static const char *grupoIdFoco(void) {
  const ColFolder *f;
  if (focus < 0 || focus >= ngroups) return "";
  f = col_folder(groups[focus]);
  return f ? f->groupId : "";
}
static int temNomeLocalFoco(void) {
  const char *chave = grupoIdFoco();
  return chave[0] && col_nome_tem(chave);
}
/* Position -> action id. Delete is always last; "Use original" slots before
   it only while this profile has an override to remove. */
static int acaoIdPos(int pos) {
  if (pos <= 0) return ACAO_ABRIR;
  if (pos == 1) return ACAO_RENOMEAR;
  if (pos == 2) return temNomeLocalFoco() ? ACAO_ORIGINAL : ACAO_APAGAR;
  return ACAO_APAGAR;
}
/* How far RIGHT may go on the focused row: read-only rows have no actions. */
static int acaoMaxima(void) {
  const char *chave = grupoIdFoco();
  if (!chave[0]) return ACAO_ABRIR;
  return temNomeLocalFoco() ? 3 : 2;
}
static void desarmarApagar(void) { apagarArmado = 0; apagarChave[0] = 0; }
static void abrirEditor(void) {
  const char *chave = grupoIdFoco();
  const ColFolder *f;
  if (!chave[0]) return;
  build();   // current titles[] after any sync
  if (focus < 0 || focus >= ngroups) return;
  f = col_folder(groups[focus]);
  snprintf(editorKey, sizeof editorKey, "%s", chave);
  snprintf(editorBuf, sizeof editorBuf, "%s", f ? f->group : "");
  editorForma = col_forma_local(chave);
  if (editorForma < 0) editorForma = col_grupo_forma_chave(keys[focus]);
  editorPin = col_local_pin(chave);
  desarmarApagar();
  editorFocus = 0;
  editorMode = 1;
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
    editorFocus = 3;   // land on Save, as the official editor submits from there
  } else if (r == TECLADO_CANCELOU) {
    editorFocus = 0;   // keep the previous name; Back still cancels the editor
  }
}
static void salvarEditor(void) {
  if (!editorBuf[0]) { editorFocus = 0; return; }
  if (!col_nome_editar(editorKey, editorBuf)) { editorFocus = 0; return; }
  col_forma_local_definir(editorKey, editorForma);   // formato do bloco (25)
  col_local_pin_definir(editorKey, editorPin);       // pin local (25)
  editorMode = 0;
  actionSel = ACAO_ABRIR;
}
static void restaurarNome(void) {
  const char *chave = grupoIdFoco();
  if (chave[0]) col_nome_restaurar(chave);
  desarmarApagar();
  actionSel = ACAO_ABRIR;
}
void colecoesui_evento(const SDL_Event *e) {
  if (!opened || e->type != SDL_KEYDOWN) return;
  lerTecladoEditor();
  if (editorMode) {
    if (teclado_aberto()) { teclado_evento(e); return; }
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        editorMode = 0; editorFocus = 0; break;
      case SDLK_UP:
        if (editorFocus > 0) editorFocus--;
        break;
      case SDLK_DOWN:
        if (editorFocus < 4) editorFocus++;
        break;
      case SDLK_LEFT:
        if (editorFocus == 1) cicloFormaEditor(-1);
        else if (editorFocus == 2) editorPin = !editorPin;
        else if (editorFocus > 0) editorFocus--;
        break;
      case SDLK_RIGHT:
        if (editorFocus == 1) cicloFormaEditor(1);
        else if (editorFocus == 2) editorPin = !editorPin;
        else if (editorFocus < 4) editorFocus++;
        break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        if (editorFocus == 0) abrirTeclado();
        else if (editorFocus == 1) cicloFormaEditor(1);
        else if (editorFocus == 2) editorPin = !editorPin;
        else if (editorFocus == 3) salvarEditor();
        else { editorMode = 0; editorFocus = 0; }
        break;
      default: break;
    }
    return;
  }
  if (col_revisao() != collectionRevision) { build(); return; }
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
      if(folderMode){folderMode=0;keepVisible(focus,ngroups);} else leave=1; break;
    case SDLK_UP:
      desarmarApagar();
      if(folderMode){if(folderFocus>0)folderFocus--;keepVisible(folderFocus,nFolders);}
      else if(focus>0){focus--;keepVisible(focus,ngroups);}
      if(!folderMode && actionSel>acaoMaxima())actionSel=acaoMaxima();
      break;
    case SDLK_DOWN:
      desarmarApagar();
      if(folderMode){if(folderFocus+1<nFolders)folderFocus++;keepVisible(folderFocus,nFolders);}
      else if(focus+1<ngroups){focus++;keepVisible(focus,ngroups);}
      if(!folderMode && actionSel>acaoMaxima())actionSel=acaoMaxima();
      break;
    case SDLK_LEFT:
      desarmarApagar();
      if (!folderMode && actionSel > ACAO_ABRIR) actionSel--;
      break;
    case SDLK_RIGHT:
      desarmarApagar();
      if (!folderMode && actionSel < acaoMaxima()) actionSel++;
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (folderMode) {
        if (folderFocus<nFolders) {
          const ColFolder *f=col_folder(folders[folderFocus]); if(f) vertudo_colecao(f);
        }
      } else if (ngroups && acaoIdPos(actionSel) == ACAO_RENOMEAR) {
        abrirEditor();
      } else if (ngroups && acaoIdPos(actionSel) == ACAO_ORIGINAL) {
        restaurarNome();
      } else if (ngroups && acaoIdPos(actionSel) == ACAO_APAGAR) {
        const char *chave = grupoIdFoco();
        if (!apagarArmado || strcmp(apagarChave, chave)) {
          apagarArmado = 1;
          snprintf(apagarChave, sizeof apagarChave, "%s", chave);
        } else {
          col_local_apagar(chave);
          desarmarApagar();
          actionSel = ACAO_ABRIR;
        }
      } else if (ngroups) {
        nFolders=col_grupo_chave(keys[focus],folders,COL_MAX);
        if(nFolders==1){const ColFolder *f=col_folder(folders[0]);if(f)vertudo_colecao(f);}
        else if(nFolders>1){folderMode=1;folderFocus=0;scrollY=0;}
      }
      break;
    default: break;
  }
}

static void desenharEditor(Uint32 agora, float dt) {
  float x=96, y=48, w=NV_TELA_W-192;
  gfx_cor((GfxRect){0,0,NV_TELA_W,NV_TELA_H},0,C_BG,C_BG,C_BG,1);
  { TxtLinha t=txt_linha(TXT_V2_TIT,"Edit collection",255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
  { TxtLinha t=txt_linha(TXT_V2_24,"Name, tile shape and pin stay on this TV and this profile",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
  { float fy=y+168, bg=editorFocus==0?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,96},24.0f/96.0f,bg,bg,bg,1);
    if(editorFocus==0) gfx_anel((GfxRect){x,fy,w,96},24.0f/96.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,editorBuf[0]?editorBuf:"Collection name",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+30,1); } }
  { float fy=y+280, bg=editorFocus==1?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==1) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Tile Shape",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,formaNomeEditor(editorForma),200,200,200,255); txt_desenhar_alpha(t,x+w-220,fy+20,1); } }
  { float fy=y+368, bg=editorFocus==2?C_FOCUS:C_CARD;
    gfx_cor((GfxRect){x,fy,w,72},24.0f/72.0f,bg,bg,bg,1);
    if(editorFocus==2) gfx_anel((GfxRect){x,fy,w,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Pin to Top",255,255,255,255); txt_desenhar_alpha(t,x+32,fy+20,1); }
    { TxtLinha t=txt_linha(TXT_V2_ROT,editorPin?"On":"Off",200,200,200,255); txt_desenhar_alpha(t,x+w-220,fy+20,1); } }
  { float by=y+456, bw=260, gap=24;
    gfx_cor((GfxRect){x,by,bw,72},24.0f/72.0f,editorFocus==3?C_FOCUS:C_CARD,editorFocus==3?C_FOCUS:C_CARD,editorFocus==3?C_FOCUS:C_CARD,1);
    if(editorFocus==3) gfx_anel((GfxRect){x,by,bw,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Save",255,255,255,255); txt_desenhar_alpha(t,x+80,by+20,1); }
    gfx_cor((GfxRect){x+bw+gap,by,bw,72},24.0f/72.0f,editorFocus==4?C_FOCUS:C_CARD,editorFocus==4?C_FOCUS:C_CARD,editorFocus==4?C_FOCUS:C_CARD,1);
    if(editorFocus==4) gfx_anel((GfxRect){x+bw+gap,by,bw,72},24.0f/72.0f,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,"Cancel",255,255,255,255); txt_desenhar_alpha(t,x+bw+gap+62,by+20,1); } }
  { TxtLinha t=txt_linha(TXT_V2_24,"OK on the name opens the keyboard · Left/Right changes shape or pin · Back cancels",179,179,179,255); txt_desenhar_alpha(t,x,y+552,1); }
  if (teclado_aberto()) { teclado_atualizar(dt, agora); teclado_desenhar(agora); }
}

void colecoesui_desenhar(Uint32 agora) {
  int i; float x=96, y=48, w=NV_TELA_W-192;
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
    { TxtLinha t=txt_linha(TXT_V2_24,"Folders",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
  } else {
    { TxtLinha t=txt_linha(TXT_V2_TIT,"Collections",255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_24,"Create and manage your custom collections",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
    { TxtLinha t=txt_linha(TXT_V2_24,"Left/Right: Rename / Use original / Delete · editor has Pin to Top",140,140,140,255); txt_desenhar_alpha(t,x,y+120,1); }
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
    TxtLinha t=txt_linha(TXT_V2_24,"No collections yet. Your account collections appear here after a sync.",179,179,179,255); txt_desenhar_alpha(t,x,y+190,1); return;
  }
  gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
  for (i=0;i<ngroups;i++) {
    float cy=LIST_TOP+i*CARD_STEP-scrollY, bg=i==focus?C_FOCUS:C_CARD;
    if(cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
    int idx[COL_MAX], count=col_grupo_chave(keys[i],idx,COL_MAX);
    const ColFolder *primeira=col_folder(groups[i]);
    int local = primeira && primeira->groupId[0] && col_nome_tem(primeira->groupId);
    int pin = primeira && primeira->groupId[0] && col_local_pin(primeira->groupId);
    gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,bg,bg,bg,1);
    if(i==focus) gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,titles[i],255,255,255,255); txt_desenhar_alpha(t,x+40,cy+32,1); }
    { char sub[128];
      snprintf(sub,sizeof sub,count==1?"1 folder":"%d folders",count);
      if(local){ size_t n=strlen(sub); snprintf(sub+n,sizeof sub-n,"%s"," · Renamed on this TV"); }
      if(pin){ size_t n=strlen(sub); snprintf(sub+n,sizeof sub-n,"%s"," · Pinned on this TV"); }
      TxtLinha t=txt_linha(TXT_V2_24,sub,179,179,179,255); txt_desenhar_alpha(t,x+40,cy+76,1); }
    /* Actions sit on the focused card, the position the official card uses.
       Right-aligned sequence: Rename, [Use original], Delete. */
    if (i==focus && primeira) {
      if (primeira->groupId[0]) {
        int selId = acaoIdPos(actionSel);
        float ax = x+w-40-(local?540:320);
        { int ren=selId==ACAO_RENOMEAR;
          gfx_cor((GfxRect){ax,cy+40,150,64},24.0f/64.0f,ren?C_FOCUS:bg,ren?C_FOCUS:bg,ren?C_FOCUS:bg,1);
          if(ren) gfx_anel((GfxRect){ax,cy+40,150,64},24.0f/64.0f,2,1,1,1,1);
          { TxtLinha t=txt_linha(TXT_V2_24,"Rename",255,255,255,255); txt_desenhar_alpha(t,ax+34,cy+58,1); } }
        if (local) {
          int orig=selId==ACAO_ORIGINAL;
          gfx_cor((GfxRect){ax+170,cy+40,180,64},24.0f/64.0f,orig?C_FOCUS:bg,orig?C_FOCUS:bg,orig?C_FOCUS:bg,1);
          if(orig) gfx_anel((GfxRect){ax+170,cy+40,180,64},24.0f/64.0f,2,1,1,1,1);
          { TxtLinha t=txt_linha(TXT_V2_24,"Use original",255,255,255,255); txt_desenhar_alpha(t,ax+194,cy+58,1); } }
        { float dx = ax + (local?370:170); int del = selId==ACAO_APAGAR;
          int armado = apagarArmado && !strcmp(apagarChave, primeira->groupId);
          gfx_cor((GfxRect){dx,cy+40,150,64},24.0f/64.0f,del?C_FOCUS:bg,del?C_FOCUS:bg,del?C_FOCUS:bg,1);
          if(del) gfx_anel((GfxRect){dx,cy+40,150,64},24.0f/64.0f,2,1,1,1,1);
          { TxtLinha t=txt_linha(TXT_V2_ROT,armado?"Delete?":"Delete",255,255,255,255); txt_desenhar_alpha(t,dx+40,cy+58,1); } }
      } else {
        TxtLinha t=txt_linha(TXT_V2_24,"Read-only",179,179,179,255); txt_desenhar_alpha(t,x+w-210,cy+58,1);
      }
    }
  }
  gfx_sem_recorte();
}
#endif
