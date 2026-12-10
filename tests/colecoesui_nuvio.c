#define NV_TPK_NUVIO_HOME 1
#include "../src/colecoesui.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ColFolder data[8];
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
// Escrita local (25/#23): pin, delete, criar e ordem chegam ao store com a
// chave certa; a persistencia/name fica em tests/colecoes.c.
static int pinG2, pinG5, pinChamadas, pinSalva=-1; static char pinChave[64];
int col_local_pin(const char *g){if(!strcmp(g,"g2"))return pinG2; if(!strcmp(g,"g5"))return pinG5; return 0;}
int col_local_pin_definir(const char *g,int p){pinChamadas++;snprintf(pinChave,sizeof pinChave,"%s",g);pinSalva=p;if(!strcmp(g,"g2"))pinG2=p; if(!strcmp(g,"g5"))pinG5=p; return 1;}
static int apagarChamadas; static char apagarEstub[64];
int col_local_apagar(const char *g){apagarChamadas++;snprintf(apagarEstub,sizeof apagarEstub,"%s",g);return 1;}
static int criarChamadas; static char criarChave[64], criarTexto[64];
int col_local_tem(const char *g){(void)g;return 0;}
int col_local_apagado(const char *g){(void)g;return 0;}
int col_local_n(void){return 0;}
const char *col_local_id(int i){(void)i;return NULL;}
const char *col_local_titulo(int i){(void)i;return NULL;}
int col_local_criar(const char *g,const char *t){criarChamadas++;snprintf(criarChave,sizeof criarChave,"%s",g);snprintf(criarTexto,sizeof criarTexto,"%s",t);revision++;return 1;}
int col_local_renomear(const char *g,const char *t){return col_nome_editar(g,t);}
static int ordemChamadas, ordemN; static char ordemChaves[8][96];
int col_local_ordem_pos(const char *c){int i;for(i=0;i<ordemN;i++)if(!strcmp(ordemChaves[i],c))return i;return 1<<28;}
void col_local_ordem_definir(const char **chs,int n){int i;ordemChamadas++;ordemN=n<8?n:8;for(i=0;i<ordemN;i++)snprintf(ordemChaves[i],sizeof ordemChaves[i],"%s",chs[i]);revision++;}
// Opcoes de exibicao (#25) e pastas do draft: chegam ao store so no Save.
static int dispChamadas,dispTem,dispGlow=-1,dispView=-1,dispShowAll=-1; static char dispChave[64],dispBackdrop[512];
int col_local_disp(const char *g,char *bd,unsigned n,int *gl,int *vw,int *sa){(void)g;if(!dispTem)return 0;if(bd&&n)snprintf(bd,n,"%s",dispBackdrop);if(gl)*gl=dispGlow;if(vw)*vw=dispView;if(sa)*sa=dispShowAll;return 1;}
int col_local_disp_definir(const char *g,const char *bd,int gl,int vw,int sa){dispChamadas++;snprintf(dispChave,sizeof dispChave,"%s",g);snprintf(dispBackdrop,sizeof dispBackdrop,"%s",bd?bd:"");dispGlow=gl;dispView=vw;dispShowAll=sa;dispTem=1;return 1;}
static int addPastaChamadas,remPastaChamadas,movPastaChamadas; static char addGid[64],addId[96],remGid[64],remId[96];
int col_local_pasta_adicionar(const ColFolder *f){addPastaChamadas++;snprintf(addGid,sizeof addGid,"%s",f->groupId);snprintf(addId,sizeof addId,"%s",f->id);revision++;return 1;}
int col_local_pasta_remover(const char *g,const char *fid){remPastaChamadas++;snprintf(remGid,sizeof remGid,"%s",g);snprintf(remId,sizeof remId,"%s",fid);revision++;return 1;}
int col_local_mover_pasta(const char *g,const char *fid,int d){(void)g;(void)fid;(void)d;movPastaChamadas++;return 0;}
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
void gfx_icone(GfxRect r,const char *n,float cr,float cg,float cb,float ca){(void)r;(void)n;(void)cr;(void)cg;(void)cb;(void)ca;}
void gfx_recorte(float x,float y,float w,float h){(void)x;(void)y;(void)w;(void)h;clipCalls++;clipLevel++;}
void gfx_sem_recorte(void){unclipCalls++;clipLevel--;assert(clipLevel==0);}
TxtLinha txt_linha(TxtEstilo s,const char *t,int r,int g,int b,int a){TxtLinha x={0};(void)s;(void)t;(void)r;(void)g;(void)b;(void)a;return x;}
int txt_largura(TxtEstilo s,const char *t){(void)s;(void)t;return 0;}
void txt_desenhar_alpha(TxtLinha t,float x,float y,float a){(void)t;(void)x;(void)y;(void)a;}
Uint32 SDL_GetTicks(void){static Uint32 t=1000;return t++;}
static void event(SDL_Keycode k){SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_KEYDOWN;e.key.keysym.sym=k;colecoesui_evento(&e);}
// Abre o editor pela acao de edit (posicao 1) e sai pelo edit da primeira
// pasta do draft: titulo0 backdrop1 pin2 glow3 view4 showall5 forma6
// (original7 quando ha override) -> reorder7/8, edit8/9.
static void abrirPastasPeloEditor(void){
  event(SDLK_LEFT); event(SDLK_LEFT); event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando());
  { int k, n = 8 + (colecoesui_editor_foco() > 7 ? 0 : 0); (void)n;
    /* sem override ate aqui no helper: 8 DOWNs ate o edit da pasta 0 */
    for(k=0;k<8;k++) event(SDLK_DOWN); }
  event(SDLK_RETURN);
}
static void group(int i,const char *id,const char *name){snprintf(data[i].groupId,sizeof data[i].groupId,"%s",id);snprintf(data[i].group,sizeof data[i].group,"%s",name);snprintf(data[i].title,sizeof data[i].title,"Folder %d",i);snprintf(data[i].id,sizeof data[i].id,"f%d",i);}
int main(void){int i;
  count=8; group(0,"multi","Collection A");group(1,"multi","Collection A");
  group(2,"g2","Collection B");group(3,"g3","Collection C");group(4,"g4","Collection D");
  group(5,"g5","Collection E");group(6,"g6","Collection F");
  { char longId[64]; memset(longId,'x',63); longId[63]='\0'; group(7,longId,"Collection G"); }
  assert(colecoesui_iniciar()); assert(colecoesui_grupos_n()==7);
  assert(snapshotCalls==1); // unchanged revisions reuse the built group snapshot
  // #23: o foco oficial comeca em "+ New Collection" (foco()==-1); o primeiro
  // DOWN cai no reorder do primeiro cartao.
  assert(colecoesui_foco_novo() && colecoesui_foco()==-1 && colecoesui_acao()==0);
  // A 63-byte groupId must survive the collection_ prefix and round-trip
  // through the same lookup used by the Collections card activation. Com o
  // cartao so com icones, as pastas abrem pelo campo Folders do editor.
  for(i=0;i<7;i++)event(SDLK_DOWN);
  assert(colecoesui_foco()==6);
  abrirPastasPeloEditor(); assert(opened==7 && !colecoesui_editando());
  colecoesui_iniciar();   // singleton oficial: o foco sobrevive a remontagem
  assert(colecoesui_foco()==6);
  for(i=0;i<6;i++)event(SDLK_UP);
  // Groups with multiple folders open an explicit folder picker; Back returns
  // to the same collection card instead of silently opening folder zero.
  abrirPastasPeloEditor();
  assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  colecoesui_desenhar(0);
  assert(clipCalls==unclipCalls&&clipCalls>0&&clipLevel==0);
  revision++; event(SDLK_RETURN); // stale OK rebuilds once, then is consumed
  assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  assert(snapshotCalls==2);
  abrirPastasPeloEditor();
  assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  event(SDLK_DOWN); assert(colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  // Reenter, choose the second folder and preserve the picker selection while
  // the global View All overlay is open. Its Back closes the overlay first;
  // the collection route remains mounted with the same folder focused.
  abrirPastasPeloEditor(); event(SDLK_DOWN); event(SDLK_RETURN); assert(opened==1);
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  colecoesui_desenhar(0); // the overlay's open/close does not remount this route
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); // Back in the picker returns to its collection row.
  colecoesui_desenhar(0);
  // EDITOR DE PASTAS NO DRAFT (#25): reorder do cartao de pasta troca no
  // draft, Back cancela restaurando, e so o Save persiste via mover_pasta.
  event(SDLK_LEFT); event(SDLK_LEFT); event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando() && colecoesui_editor_pastas()==2);
  for(i=0;i<7;i++)event(SDLK_DOWN);                     // -> reorder da pasta 0
  assert(colecoesui_editor_foco()==7);
  event(SDLK_RETURN);                                   // abre a sessao
  event(SDLK_DOWN);                                     // pasta 0 desce no draft
  assert(colecoesui_editor_foco()==10);                 // foco acompanha a pasta que move
  event(SDLK_AC_BACK);                                  // cancela: ordem inicial volta
  assert(colecoesui_editando() && !colecoesui_editor_dialogo());
  event(SDLK_AC_BACK);                                  // limpo: sai sem dialogo
  assert(!colecoesui_editando());
  event(SDLK_RETURN); assert(colecoesui_editando());    // reabre (acao edit continua)
  for(i=0;i<7;i++)event(SDLK_DOWN);
  event(SDLK_RETURN); event(SDLK_DOWN); event(SDLK_RETURN);  // troca e confirma no draft
  for(i=0;i<4;i++)event(SDLK_DOWN);                     // pasta movida -> Save (base7+2*3+1=14)
  assert(colecoesui_editor_foco()==14);
  movPastaChamadas=0; editChamadas=0;
  event(SDLK_RETURN);                                   // Save
  assert(!colecoesui_editando() && movPastaChamadas>=1 && editChamadas==1);
  editChamadas=0; formaChamadas=0; pinChamadas=0; dispChamadas=0;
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
  // EDITOR (#23): LEFT/RIGHT escolhe reorder/edit/delete; edit abre o editor
  // local, o teclado devolve o nome inteiro e Save entrega groupId+texto ao
  // store. Nome original vive no campo ED_ORIGINAL do editor.
  colecoesui_iniciar();
  for(i=0;i<4;i++)event(SDLK_UP);
  assert(colecoesui_foco()==1);   // Collection B, groupId g2
  assert(colecoesui_acao()==0);   // remontagem volta ao reorder (iniciar)
  event(SDLK_LEFT);  assert(colecoesui_acao()==0);
  event(SDLK_RIGHT); assert(colecoesui_acao()==1);
  event(SDLK_RETURN); assert(colecoesui_editando());
  event(SDLK_RETURN); assert(teclado_aberto());       // OK on the name field
  assert(!strcmp(teclado_texto(),"Collection B"));    // starts from the shown name
  snprintf(kbTexto,sizeof kbTexto,"My B");
  kbAberto=0; kbResultado=TECLADO_PRONTO;             // modal Concluir
  colecoesui_desenhar(0);                             // teclado devolve o foco a Row Title (0)
  assert(colecoesui_editor_foco()==0);
  event(SDLK_DOWN); event(SDLK_DOWN);                 // -> Pin Above Catalogs (2)
  event(SDLK_RIGHT);                                  // Off -> On
  for(i=0;i<4;i++)event(SDLK_DOWN);                   // -> Tile Shape (6)
  event(SDLK_RIGHT);                                  // Wide -> Square (ordem oficial)
  colecoesui_desenhar(0);
  for(i=0;i<5;i++)event(SDLK_DOWN);                   // -> Save (11)
  event(SDLK_RETURN);                                 // Save
  assert(!colecoesui_editando() && editChamadas==1);
  assert(pinChamadas==1 && !strcmp(pinChave,"g2") && pinSalva==1 && pinG2==1);
  assert(formaChamadas==1 && !strcmp(formaChave,"g2") && formaSalva==COL_FORMA_QUADRADO);
  assert(dispChamadas==1 && !strcmp(dispChave,"g2") && dispGlow==1 && dispView==0 && dispShowAll==1);
  assert(!strcmp(editChave,"g2") && !strcmp(editTexto,"My B") && colecoesui_acao()==0);
  event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando());
  event(SDLK_AC_BACK); assert(!colecoesui_editando() && editChamadas==1);   // limpo: sai direto
  nomeTemG2=1;
  event(SDLK_LEFT); event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando());
  for(i=0;i<7;i++)event(SDLK_DOWN);                   // -> Use original name (7, com override)
  event(SDLK_RETURN);                                 // draft: so marca, nada grava ainda
  assert(colecoesui_editando() && restChamadas==0);
  event(SDLK_AC_BACK);                                // sujo: dialogo de nao-salvo
  assert(colecoesui_editor_dialogo()==1 && colecoesui_editando());
  event(SDLK_DOWN);                                   // Save -> Cancel (descartar)
  event(SDLK_RETURN);
  assert(!colecoesui_editando() && !colecoesui_editor_dialogo() && restChamadas==0 && editChamadas==1);
  event(SDLK_LEFT); event(SDLK_RIGHT); event(SDLK_RETURN); assert(colecoesui_editando());
  for(i=0;i<7;i++)event(SDLK_DOWN);
  event(SDLK_RETURN);                                 // usar original de novo
  for(i=0;i<5;i++)event(SDLK_DOWN);                   // -> Save (12 com a linha original)
  event(SDLK_RETURN);
  assert(restChamadas==1 && editChamadas==1 && !colecoesui_editando());
  colecoesui_desenhar(0);
  // DELETE (#23): a acao delete abre o dialogo oficial; Back cancela, a
  // segunda posicao e Cancel, e confirmar apaga no store e devolve o foco ao
  // botao New (focusKey="new" do oficial).
  event(SDLK_RIGHT); event(SDLK_RIGHT);
  assert(colecoesui_acao()==2);
  event(SDLK_RETURN); assert(colecoesui_apagando() && apagarChamadas==0);
  colecoesui_desenhar(0);
  assert(clipCalls==unclipCalls&&clipLevel==0);
  event(SDLK_AC_BACK); assert(!colecoesui_apagando() && apagarChamadas==0);
  event(SDLK_RETURN); assert(colecoesui_apagando());
  event(SDLK_DOWN);                                   // Delete -> Cancel
  event(SDLK_RETURN); assert(!colecoesui_apagando() && apagarChamadas==0);
  event(SDLK_RETURN); assert(colecoesui_apagando());  // reabre com Delete focado
  event(SDLK_RETURN);                                 // confirma
  assert(apagarChamadas==1 && !strcmp(apagarEstub,"g2"));
  assert(colecoesui_foco_novo());
  colecoesui_desenhar(0);
  // NEW (#23): OK em "+ New Collection" abre o editor de colecao nova; Save
  // cria o registro local com o groupId gerado.
  event(SDLK_RETURN); assert(colecoesui_editando());
  event(SDLK_RETURN); assert(teclado_aberto());
  assert(teclado_texto()[0]=='\0');
  snprintf(kbTexto,sizeof kbTexto,"Mineira");
  kbAberto=0; kbResultado=TECLADO_PRONTO;
  colecoesui_desenhar(0);
  assert(!colecoesui_editor_salvavel());              // canSaveCollectionDraft: falta pasta
  for(i=0;i<8;i++)event(SDLK_DOWN);                   // -> Save (8, desabilitado)
  event(SDLK_RETURN);                                 // OK no Save desabilitado: nada
  assert(colecoesui_editando() && criarChamadas==0);
  event(SDLK_AC_BACK);                                // sujo incompleto: so Cancel
  assert(colecoesui_editor_dialogo()==1);
  event(SDLK_RETURN);                                 // descarta
  assert(!colecoesui_editando() && criarChamadas==0);
  event(SDLK_RETURN); assert(colecoesui_editando());  // New de novo
  event(SDLK_RETURN); assert(teclado_aberto());
  snprintf(kbTexto,sizeof kbTexto,"Mineira");
  kbAberto=0; kbResultado=TECLADO_PRONTO;
  colecoesui_desenhar(0);
  for(i=0;i<7;i++)event(SDLK_DOWN);                   // -> Add Folder (7)
  event(SDLK_RETURN);                                 // abre o seletor de pastas
  event(SDLK_RETURN);                                 // escolhe a primeira: draft ganha a pasta
  assert(colecoesui_editor_pastas()==1 && colecoesui_editor_salvavel());
  for(i=0;i<4;i++)event(SDLK_DOWN);                   // -> Save (11)
  event(SDLK_RETURN);                                 // Save: cria a colecao e copia a pasta
  assert(!colecoesui_editando() && criarChamadas==1 && addPastaChamadas>=1);
  assert(!strcmp(criarTexto,"Mineira") && !strcmp(addGid,criarChave) && !colecoesui_foco_novo());
  // PIN: colecao pinada sobe para o topo da lista na reconstrucao, e o foco
  // acompanha a colecao que estava focada (g2, indice 1 -> 2 apos o pin).
  pinG2=0; pinG5=1; revision++;
  colecoesui_iniciar();
  assert(colecoesui_foco()==2);
  event(SDLK_UP); event(SDLK_UP);
  assert(colecoesui_foco()==0);
  abrirPastasPeloEditor(); assert(opened==5);         // g5 (Collection E) no topo
  // REORDER (#23): OK no reorder abre a sessao, Up/Down movem a colecao,
  // Back cancela restaurando a ordem, OK confirma e grava a nova ordem.
  event(SDLK_LEFT); assert(colecoesui_acao()==0);
  event(SDLK_RETURN); assert(colecoesui_reordenando());
  event(SDLK_DOWN); assert(colecoesui_foco()==1);
  event(SDLK_AC_BACK); assert(!colecoesui_reordenando());
  event(SDLK_RETURN); assert(colecoesui_reordenando());
  event(SDLK_DOWN); assert(colecoesui_foco()==1);
  event(SDLK_RETURN); assert(!colecoesui_reordenando());
  assert(ordemChamadas==1 && ordemN==7);
  assert(!strcmp(ordemChaves[0],"multi") && !strcmp(ordemChaves[1],"g5"));
  colecoesui_desenhar(0);
  assert(clipCalls==unclipCalls&&clipLevel==0);
  printf("collections route: New focus, editor draft/save/unsaved, folder add/reorder/delete, delete dialog, pin reorder, move session PASS\n");
  return 0;
}
