#define NV_TPK_NUVIO_HOME 1
#include "../src/colecoesui.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ColFolder data[16];
static int count, opened=-1;
static unsigned revision;
static int clipCalls, unclipCalls, clipLevel, snapshotCalls, groupQueryCalls;
int col_n(void){snapshotCalls++;return count;}
unsigned col_revisao(void){return revision;}
const ColFolder *col_folder(int i){return i>=0&&i<count?&data[i]:NULL;}
void col_chave_pasta(const ColFolder *f,char *d,unsigned n){snprintf(d,n,"collection_%s",f?f->groupId:"");}
int col_grupo_chave(const char *k,int *out,int max){int i,n=0;groupQueryCalls++;for(i=0;i<count&&n<max;i++){char s[192];col_chave_pasta(&data[i],s,sizeof s);if(!strcmp(s,k))out[n++]=i;}return n;}
void vertudo_colecao(const ColFolder *f){opened=(int)(f-data);}
// Nome local: o teste da tela prova que a acao chega no store com o groupId
// certo; a persistencia e o isolamento por perfil ficam em tests/colecoes.c.
static int nomeTemG2, editChamadas, restChamadas;
static char editChave[64], editTexto[64];
int col_nome_tem(const char *g){return !strcmp(g,"g2")&&nomeTemG2;}
int col_nome_editar(const char *g,const char *t){editChamadas++;snprintf(editChave,sizeof editChave,"%s",g);snprintf(editTexto,sizeof editTexto,"%s",t);if(!strcmp(g,"g2"))nomeTemG2=1;return 1;}
int col_nome_restaurar(const char *g){(void)g;restChamadas++;nomeTemG2=0;return 1;}
static int formaTem, formaValor=-1, formaChamadas, formaSalva=-99; static char formaChave[64];
int col_forma_local_tem(const char *g){(void)g;return formaTem;}
int col_forma_local(const char *g){(void)g;return formaTem?formaValor:-1;}
int col_forma_local_definir(const char *g,int f){formaChamadas++;snprintf(formaChave,sizeof formaChave,"%s",g);formaSalva=f;if(f<0)formaTem=0;else{formaTem=1;formaValor=f;}return 1;}
int col_grupo_forma_chave(const char *k){(void)k;return COL_FORMA_PAISAGEM;}
// Escrita local (25): pin e delete chegam ao store com o groupId certo; a
// persistencia fica em tests/colecoes.c.
static int pinG2, pinG5, pinChamadas, pinSalva=-1; static char pinChave[64];
int col_local_pin(const char *g){if(!strcmp(g,"g2"))return pinG2; if(!strcmp(g,"g5"))return pinG5; return 0;}
int col_local_pin_definir(const char *g,int p){pinChamadas++;snprintf(pinChave,sizeof pinChave,"%s",g);pinSalva=p;if(!strcmp(g,"g2"))pinG2=p; if(!strcmp(g,"g5"))pinG5=p; return 1;}
static int apagarChamadas; static char apagarEstub[64];
int col_local_apagar(const char *g){apagarChamadas++;snprintf(apagarEstub,sizeof apagarEstub,"%s",g);return 1;}
// Teclado compartilhado (teclado.h): o teste fecha a modal na mao e injeta o
// valor inteiro que ela devolveria.
static int kbAberto, kbResultado; static char kbTexto[64];
void teclado_abrir_com(const char*titulo,const char*dica,int max,const char*alfabeto,const char*inicial){(void)titulo;(void)dica;(void)max;(void)alfabeto;kbAberto=1;snprintf(kbTexto,sizeof kbTexto,"%s",inicial?inicial:"");}
void teclado_tipo(int t){(void)t;}
void teclado_permitir_vazio(int p){(void)p;}
int teclado_aberto(void){return kbAberto;}
void teclado_evento(const SDL_Event *e){(void)e;}
int teclado_resultado(void){int r=kbResultado;kbResultado=0;return r;}
const char *teclado_texto(void){return kbTexto;}
void teclado_atualizar(float dt,Uint32 agora){(void)dt;(void)agora;}
void teclado_desenhar(Uint32 agora){(void)agora;}
void gfx_cor(GfxRect r,float round,float red,float green,float blue,float a){(void)r;(void)round;(void)red;(void)green;(void)blue;(void)a;}
void gfx_anel(GfxRect r,float round,float width,float red,float green,float blue,float a){(void)r;(void)round;(void)width;(void)red;(void)green;(void)blue;(void)a;}
void gfx_recorte(float x,float y,float w,float h){(void)x;(void)y;(void)w;(void)h;clipCalls++;clipLevel++;}
void gfx_sem_recorte(void){unclipCalls++;clipLevel--;assert(clipLevel==0);}
TxtLinha txt_linha(TxtEstilo s,const char *t,int r,int g,int b,int a){TxtLinha x={0};(void)s;(void)t;(void)r;(void)g;(void)b;(void)a;return x;}
void txt_desenhar_alpha(TxtLinha t,float x,float y,float a){(void)t;(void)x;(void)y;(void)a;}
static void event(SDL_Keycode k){SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_KEYDOWN;e.key.keysym.sym=k;colecoesui_evento(&e);}
static void group(int i,const char *id,const char *name){snprintf(data[i].groupId,sizeof data[i].groupId,"%s",id);snprintf(data[i].group,sizeof data[i].group,"%s",name);snprintf(data[i].title,sizeof data[i].title,"Folder %d",i);}
int main(void){int i;
  count=8; group(0,"multi","Collection A");group(1,"multi","Collection A");
  group(2,"g2","Collection B");group(3,"g3","Collection C");group(4,"g4","Collection D");
  group(5,"g5","Collection E");group(6,"g6","Collection F");
  { char longId[64]; memset(longId,'x',63); longId[63]='\0'; group(7,longId,"Collection G"); }
  assert(colecoesui_iniciar()); assert(colecoesui_grupos_n()==7);
  assert(snapshotCalls==1); // unchanged revisions reuse the built group snapshot
  // A 63-byte groupId must survive the collection_ prefix and round-trip
  // through the same lookup used by the Collections card activation.
  event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN);
  assert(colecoesui_foco()==6);
  event(SDLK_RETURN); assert(opened==7);
  colecoesui_iniciar();
  for(i=0;i<6;i++)event(SDLK_UP);
  // Groups with multiple folders open an explicit folder picker; Back returns
  // to the same collection card instead of silently opening folder zero.
  event(SDLK_RETURN); assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  colecoesui_desenhar(0);
  assert(clipCalls==unclipCalls&&clipCalls>0&&clipLevel==0);
  revision++; event(SDLK_RETURN); // stale OK rebuilds once, then is consumed
  assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  assert(snapshotCalls==2);
  event(SDLK_RETURN); assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  event(SDLK_DOWN); assert(colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  // Reenter, choose the second folder and preserve the picker selection while
  // the global View All overlay is open. Its Back closes the overlay first;
  // the collection route remains mounted with the same folder focused.
  event(SDLK_RETURN); event(SDLK_DOWN); event(SDLK_RETURN); assert(opened==1);
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  colecoesui_desenhar(0); // the overlay's open/close does not remount this route
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); // Back in the picker returns to its collection row.
  colecoesui_desenhar(0);
  for(i=0;i<5;i++)event(SDLK_DOWN);
  assert(colecoesui_foco()==5&&colecoesui_scroll()>0);
  {
    float oldScroll=colecoesui_scroll();
    groupQueryCalls=0;
    colecoesui_desenhar(0);
    assert(groupQueryCalls==5); // only the five visible cards need folder counts
    assert(snapshotCalls==2); // drawing at the same revision skips the full rebuild
    assert(colecoesui_iniciar());
    assert(colecoesui_foco()==5 && colecoesui_scroll()==oldScroll);
    assert(snapshotCalls==2);
    colecoesui_desenhar(0);
    assert(groupQueryCalls==10);
    assert(LIST_TOP+5*CARD_STEP-colecoesui_scroll()>=LIST_TOP);
    assert(LIST_TOP+5*CARD_STEP-colecoesui_scroll()+CARD_H<=LIST_BOTTOM);
  }
  assert(clipCalls==unclipCalls&&clipCalls>0&&clipLevel==0);
  // CARD ACTION EDITOR (checkpoint 25): LEFT/RIGHT on a row selects Rename or
  // Use original, OK opens the local-name editor, the shared keyboard returns
  // the whole value, and Save hands the groupId + text to the store. Back
  // cancels without writing; the original action removes the local name.
  colecoesui_iniciar();
  for(i=0;i<7;i++)event(SDLK_UP);
  assert(colecoesui_foco()==0 && colecoesui_acao()==0);
  event(SDLK_DOWN);
  assert(colecoesui_foco()==1);   // Collection B, groupId g2
  event(SDLK_RIGHT); assert(colecoesui_acao()==1);
  event(SDLK_LEFT);  assert(colecoesui_acao()==0);
  event(SDLK_RIGHT);
  event(SDLK_RETURN); assert(colecoesui_editando());
  event(SDLK_RETURN); assert(teclado_aberto());       // OK on the name field
  assert(!strcmp(teclado_texto(),"Collection B"));    // starts from the shown name
  snprintf(kbTexto,sizeof kbTexto,"My B");
  kbAberto=0; kbResultado=TECLADO_PRONTO;             // modal Concluir
  colecoesui_desenhar(0);                             // no update hook in app.c
  event(SDLK_UP);                                     // Save -> Pin to Top
  event(SDLK_RIGHT);                                  // Off -> On
  event(SDLK_UP);                                     // Pin to Top -> Tile Shape
  event(SDLK_RIGHT);                                  // Wide -> Square (ordem oficial)
  colecoesui_desenhar(0);
  event(SDLK_DOWN);                                   // Tile Shape -> Pin to Top
  event(SDLK_DOWN);                                   // Pin to Top -> Save
  event(SDLK_RETURN);                                 // Save
  assert(!colecoesui_editando() && editChamadas==1);
  assert(pinChamadas==1 && !strcmp(pinChave,"g2") && pinSalva==1 && pinG2==1);
  assert(formaChamadas==1 && !strcmp(formaChave,"g2") && formaSalva==COL_FORMA_QUADRADO);
  assert(!strcmp(editChave,"g2") && !strcmp(editTexto,"My B") && colecoesui_acao()==0);
  event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando());
  event(SDLK_AC_BACK); assert(!colecoesui_editando() && editChamadas==1);
  nomeTemG2=1;
  event(SDLK_RIGHT);   // acao ja estava em Rename (1): vai para Use original (2)
  assert(colecoesui_acao()==2);
  event(SDLK_RETURN);
  assert(restChamadas==1 && colecoesui_acao()==0);
  colecoesui_desenhar(0);
  // CARD ACTION DELETE (25): sem nome local as posicoes sao Abrir/Renomear/
  // Apagar. O primeiro OK arma ("Delete?"), o segundo executa no store; mover
  // desarma. Apos apagar a acao volta para Abrir.
  event(SDLK_RIGHT); event(SDLK_RIGHT);
  assert(colecoesui_acao()==2);
  event(SDLK_RETURN); assert(apagarChamadas==0);
  colecoesui_desenhar(0);
  event(SDLK_LEFT);                                  // desarma ao sair da acao
  event(SDLK_RIGHT); event(SDLK_RETURN); assert(apagarChamadas==0);
  event(SDLK_RETURN);                                // segundo OK executa
  assert(apagarChamadas==1 && !strcmp(apagarEstub,"g2") && colecoesui_acao()==0);
  colecoesui_desenhar(0);
  // PIN: colecao pinada sobe para o topo da lista na reconstrucao, e o foco
  // acompanha a colecao que estava focada (g2, indice 1 -> 2 apos o pin).
  pinG2=0; pinG5=1; revision++;
  colecoesui_iniciar();
  assert(colecoesui_foco()==2);
  event(SDLK_UP); event(SDLK_UP);
  assert(colecoesui_foco()==0);
  event(SDLK_RETURN); assert(opened==5);             // g5 (Collection E) no topo
  assert(clipCalls==unclipCalls&&clipLevel==0);
  // collectionsScreenPerf analogs on this route (T214): navigation never
  // writes the store (only Save/Use original/Delete do), a collection synced
  // in meanwhile lands on the rebuilt list without dropping focus or scroll,
  // and removing the pin restores the snapshot order with the focus still on
  // the same collection.
  { int edits=editChamadas, pins=pinChamadas, apag=apagarChamadas, formas=formaChamadas;
    for(i=0;i<12;i++){event(SDLK_DOWN);event(SDLK_UP);event(SDLK_LEFT);event(SDLK_RIGHT);}
    assert(editChamadas==edits && pinChamadas==pins && apagarChamadas==apag && formaChamadas==formas);
  }
  { float scrollAntes=colecoesui_scroll();
    group(8,"g9","Collection H"); count=9; revision++;
    colecoesui_desenhar(0);            // rebuild on the new revision
    assert(colecoesui_grupos_n()==8);  // 9 folders, the "multi" pair shares one key
    assert(colecoesui_foco()==0);      // focus stays on g5 (still pinned, key restore)
    assert(colecoesui_scroll()==scrollAntes);  // rebuild preserves scrollTop
    pinG5=0; revision++;
    colecoesui_iniciar();              // unpinned: snapshot order again
    assert(colecoesui_foco()==4);      // g5 back at its snapshot slot (after "multi"), focus followed
  }
  printf("collections route: multi-folder choice/Back, detail selection, long-list focus scroll, local-name editor PASS\n");
  return 0;
}
