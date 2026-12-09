// TELA DE DESCANSO (2.0): o que aparece quando a tela fica parada, por cima do
// preto do esmaecer (esmaecer.h decide QUANDO; este modulo decide O QUE).
//
//   VITRINE  um titulo do catalogo em tela cheia, com aproximacao lenta, e as
//            informacoes entrando uma de cada vez: titulo (logo quando ha),
//            ano/duracao/genero e uma linha da sinopse. A cada DESC_ITEM_S a
//            tela respira no escuro e troca. OK abre o titulo (so na Home).
//   RELOGIO  hora grande em numeral fino, data, a proxima estreia da Agenda e
//            uma linha que enche ao longo do minuto. O bloco anda devagar pela
//            tela (OLED: nada fica no mesmo pixel).
//
// O update pede as texturas e escolhe os titulos; o desenho so le GLuint.
// Catalogo vazio (ou so arte sem fundo) cai no relogio.
#ifndef NV_DESCANSO_H
#define NV_DESCANSO_H

#ifdef NV_TPK_NUVIO_HOME
#define DESC_ITEM_S      13.25f  // oficial: timer de 13,25 s por slide (ambientMode.js)
#else
#define DESC_ITEM_S      20.0f   // quanto cada titulo fica na vitrine
#endif
#define DESC_ENTRA_S      2.2f   // a arte sai do preto
#define DESC_SAI_S        1.6f   // e volta ao preto no fim
#define DESC_FILA_MAX      48    // titulos sorteados por sessao de descanso

// Fontes da vitrine (indices de V_DESCANSO_FONTE).
#define DESC_FONTE_CATALOGO 0
#define DESC_FONTE_LISTA    1    // na lista + em andamento ("Continuar")

// MODO AMBIENTE (checkpoint 31): a VITRINE e a superficie de descanso do
// Nuvio oficial. Diferente do Relogio/esmaecer do Legacy, ela so entra quando
// a rota corrente permite (Home, Explorar, Ajustes, detalhe sem modal...),
// nunca no player, login, escolha de perfil, setup ou com uma modal aberta.
// A primeira tecla acorda e e consumida; o KEYUP dela tambem (app_evento).
#define DESC_AMBIENTE_FORA       0  // nao esta desenhando descanso
#define DESC_AMBIENTE_CARREGANDO 1  // fundo local gerado, sem arte ainda
#define DESC_AMBIENTE_AMOSTRA    2  // fundo local da amostra do pacote
#define DESC_AMBIENTE_TITULO     3  // arte do titulo da vez

// Quantas origens de catalogo (CatItem.origem) a selecao guarda. API para o
// coordenador ligar a Ajustes sem este modulo depender de ajustes.c.
#define DESC_AMBIENTE_ORIGENS_MAX 8
#define DESC_AMBIENTE_ORIGEM_MAX  96

// PURA (teste): fase do fundo/local antes da arte do titulo chegar. `estilo`
// so a VITRINE e ambiente; RELOGIO e ESCURECER continuam iguais ao Legacy.
int descanso_ambiente_fase(int ativo, int permitido, int estilo,
                           int temTitulo, int temAmostra);
int descanso_ambiente_fase_atual(void);

// Raiz do pacote (onde vive 00.jpg). app_iniciar chama uma vez. Guarda uma
// copia; NULL/vazio desliga a amostra local e deixa so o fundo gerado.
void descanso_ambiente_dir(const char *dirArte);
// Selecao guardada dos catalogos do descanso. `origens` = CatItem.origem;
// n <= 0 volta a aceitar todos. Copia ate DESC_AMBIENTE_ORIGENS_MAX nomes.
void descanso_ambiente_selecionar_origens(const char *const *origens, int n);

// Chamado quando o modo ambiente sai por uma tecla (nao por troca de rota).
// O proximo KEYUP tem de ser engolido: app_evento consulta a cada evento.
// Qualquer KEYDOWN que chegue ao app depois disso cancela o pendente (a press
// seguinte e uma acao de verdade, e soltar ela nao pode ser comido).
void descanso_ambiente_marcar_acordou(void);
void descanso_engolir_keyup_cancelar(void);
int  descanso_engolir_keyup(void);   // 1 uma vez; CONSOME

// Uma vez por quadro, depois de esmaecer_quadro. `ativo` = esmaecer_descanso().
void descanso_quadro(unsigned agora, float dt, int ativo, int estilo, int fonte);
// Por cima do veu preto. Chamado por esmaecer_desenhar.
void descanso_desenhar(unsigned agora);
// Indice de catalogo do titulo na vitrine agora, ou -1 (relogio, entre dois
// titulos, ou titulo ainda saindo do preto).
int  descanso_indice_em_tela(void);
// OK na vitrine: guarda o pedido; app.c consome e abre o titulo.
void descanso_pedir_abrir(void);
int  descanso_pedido_abrir(void);   // indice ou -1; CONSOME

// PURAS (teste): o item entra no filtro da fonte?
int  descanso_item_serve(int temFundo, int temTitulo, int naLista, int progresso,
                         int fonte);
// Posicao na rota do relogio (0..1 nos dois eixos) para o instante `s`.
void descanso_rota(float s, float *px, float *py);

// PURAS (teste): movimento ambiente oficial (checkpoint 31, ambientMode.js +
// components-61.css). O @keyframes ambient-motion dura 12950 ms LINEAR:
// translate(m[2],m[4]) scale(m[0]) -> translate(m[3],m[5]) scale(m[1]), com
// as porcentagens de translate da propria caixa (a tela) e escala no centro.
// So a VITRINE do modo ambiente (flag) aplica isto ao desenho; o Legacy
// continua com a arte parada (pedido do dono, 05/10).
float descanso_ambient_ease(float t);   // cubic-bezier(0.4, 0, 0.2, 1)
void descanso_ambient_transform(float ms, const float m[6],
                                float *escala, float *dx, float *dy);
int  descanso_ambient_movimentos(void);              // 7 (AMBIENT_MOTIONS)
void descanso_ambient_movimento(int i, float m[6]);  // [escA, escB, x, y, u, v]
// Proximo movimento: sorteia entre todos MENOS o atual (ambientMode.js:387).
int  descanso_ambient_movimento_sortear(int atual, unsigned semente);

// PRELOAD DO PROXIMO SLIDE (gap A10): puros (teste), so modo ambiente (flag).
// O oficial NAO pre-carrega a imagem do proximo slide: carrega backdrop+logo
// dentro de nextSlide (ambientMode.js:372-375, timeout 10 s em loadImage:110)
// e so entao exibe por 13250 ms (:423-425); o que ele pre-carrega e a LISTA
// de slides (<=30, ambientCatalogs.js:56; refresh 20 s apos a troca de
// ajustes, ambientMode.js:260-262; cache de 30 min em show:349-355). O
// nativo, que decodifica por fila assincrona, formaliza aqui o seu preload
// de imagem com teto: no maximo 1 slide adiante (DESC_AMBIENTE_PRELOAD_MAX),
// pedido so depois da metade do slide corrente e so com a arte corrente ja
// decodificada (sem competir banda de decode com o slide em tela). Fora do
// modo ambiente estes helpers devolvem 0 e o Legacy mantem a regra dele.
#define DESC_AMBIENTE_PRELOAD_MAX 1
int descanso_ambiente_preload_qtd(int filaN);   // 0..DESC_AMBIENTE_PRELOAD_MAX
int descanso_ambiente_preload_deve(int ambiente, int temArteAtual, int temProximo,
                                   float itemT, float itemS);

#endif
