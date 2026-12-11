#include "login.h"
#include "iconeapp.h"
#include "logoapp.h"
#include "sessao.h"
#include "nuvem.h"
#include "contaextra.h"   // checkpoints 08/09: servidor personalizado + codigo de sincronia (so com a flag)
#include "qrtex.h"
#include "gfx.h"
#include "text.h"
#ifdef NV_TPK_NUVIO_HOME
#include "tex_cache.h"
#include <math.h>
#endif
#include "anim.h"
#include "layout.h"
#include "teclado.h"
#include "ponteiro.h"
#include "ajustes.h"
#include "idioma.h"
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// O QR e o caminho principal, e nao por gosto. MEDIDO na resposta do servidor:
// o codigo tem 32 digitos hexadecimais e a URL ~63 caracteres. Ninguem
// transcreve isso da TV para o celular sem errar — sem QR, esta tela nao
// funciona.
#define LG_QR_LADO       440.0f
#define LG_BLOCO_W      lgBlocoW()
#define LG_PILL_W        360.0f
#define LG_PILL_H         76.0f
#define LG_EMAIL_PILL_W  560.0f
#define LG_CAMPO_W       760.0f
#define LG_CAMPO_H        88.0f
#define LG_MOSTRAR_W     150.0f
static float lgBlocoW(void) {
#ifdef NV_TOUCH_UI
  if (NV_TELA_H > NV_TELA_W) return NV_TELA_W - 2.0f * NV_MARGEM_X;
#endif
  return 1100.0f;
}

static float animBotao;
static float pulso;

// LOGIN POR E-MAIL E SENHA (#216). O QR continua sendo o caminho da TV; o
// e-mail entra como opcao ao lado dele, para quem esta num celular/tablet
// Android (escanear a propria tela nao da) ou nao tem outro aparelho. Os
// campos abrem a modal do teclado (teclado.h), que no Android chama o teclado
// do sistema e na TV oferece a grade, o ditado e o celular.
enum { LG_QR = 0, LG_EMAIL };
enum { LE_EMAIL = 0, LE_SENHA, LE_MOSTRAR, LE_ENTRAR, LE_QR, LE_N };
static int modo, foco, focoQr;
static int campoAberto = -1;
static char email[TECLADO_LONGO + 1], senha[TECLADO_LONGO + 1];
static char aviso[160];          // erro local ("preencha..."), traduzido no desenho
static float animFoco[LE_N], animFocoQr[2];
static int esperando;            // pedido de e-mail saiu, resposta ainda nao veio
static int senhaVisivel;         // "Mostrar" na senha (campo e modal)

#ifdef NV_TPK_NUVIO_HOME
// 07.1/07.2: the Smart TV route is the official QR screen. Keep the legacy
// state machine and session calls; the flag-on presentation and focus order
// follow components-01.css. The official server offers QR only, so the card
// actions are Refresh QR + Back; email stays a custom-server/Legacy route.
static int qrTemRetry(void);
enum {
  NV_LOGIN_F_SERVER = 0,
  NV_LOGIN_F_EMAIL,
  NV_LOGIN_F_PASSWORD,
  NV_LOGIN_F_SUBMIT,
  NV_LOGIN_F_TERMS,
  NV_LOGIN_F_REFRESH,
  NV_LOGIN_F_BACK
};
enum { NV_LOGIN_Z_MAIN = 0, NV_LOGIN_Z_SERVER };

// CSS components-01.css: qr-layout padding/gap, card/input/action metrics.
#define NV_LOGIN_LAYOUT_PAD 48.0f
#define NV_LOGIN_LAYOUT_GAP 36.0f
#define NV_LOGIN_CARD_W 876.0f
#define NV_LOGIN_CARD_H 852.0f
#define NV_LOGIN_CARD_PAD_X 34.0f
#define NV_LOGIN_CARD_PAD_TOP 46.0f
#define NV_LOGIN_CARD_PAD_BOTTOM 34.0f
#define NV_LOGIN_INPUT_H 66.0f
#define NV_LOGIN_ACTION_H 78.0f
#define NV_LOGIN_SERVER_D 58.0f
#define NV_LOGIN_QR_LADO 360.0f
#define NV_LOGIN_QR_PAD 18.0f
#define NV_LOGIN_GAP 12.0f
#define NV_LOGIN_FORM_W 560.0f
#define NV_LOGIN_BG 0.05098f       // #0d0d0d
#define NV_LOGIN_CARD_BG 0.06667f  // #111111
#define NV_LOGIN_PANEL_BG 0.13333f // #222222 (--card-bg)
#define NV_LOGIN_INPUT_BG 0.06275f // #101010
#define NV_LOGIN_BORDER 0.2f       // #333333

static int nvLoginZona;
static int nvLoginFoco;
static int nvLoginServerFoco;
static int nvLoginServerAberto;

// The session and the QR display use the same server-derived time limit.
#define NV_LOGIN_STATUS_RAIO 24.0f
#define NV_LOGIN_STATUS_PAD_V 18.0f
#define NV_LOGIN_STATUS_PAD_H 24.0f
static Uint32 nvLoginQrInicioMs;
static int nvLoginQrContando;
static int nvLoginQrExpirou;
static int nvLoginQrTemUrl;
static char nvLoginQrCodigo[64];
// Defined in sessao.c under the same flag (declared here; sessao.h is not
// part of this slice): short user code and manual verification URI.
extern const char *sessao_qr_codigo_curto(void);
extern const char *sessao_qr_url_manual(void);

static int nvLoginN(void) {
  return modo == LG_EMAIL ? 6 : 4;
}
static int nvLoginLimita(int i) {
  int n = nvLoginN();
  if (i < 0) return 0;
  return i >= n ? n - 1 : i;
}
static int nvLoginTipo(void) {
  if (modo == LG_EMAIL) {
    static const int ordem[] = { NV_LOGIN_F_SERVER, NV_LOGIN_F_EMAIL,
      NV_LOGIN_F_PASSWORD, NV_LOGIN_F_SUBMIT, NV_LOGIN_F_TERMS,
      NV_LOGIN_F_BACK };
    return ordem[nvLoginLimita(nvLoginFoco)];
  }
  {
    // Official DOM order: server trigger, terms link, Refresh QR, Back.
    static const int ordem[] = { NV_LOGIN_F_SERVER, NV_LOGIN_F_TERMS,
      NV_LOGIN_F_REFRESH, NV_LOGIN_F_BACK };
    return ordem[nvLoginLimita(nvLoginFoco)];
  }
}
static void nvLoginFocarTipo(int tipo) {
  int i;
  for (i = 0; i < nvLoginN(); i++) {
    nvLoginFoco = i;
    if (nvLoginTipo() == tipo) return;
  }
  nvLoginFoco = nvLoginLimita(nvLoginFoco);
}
static int nvLoginMoverQr(SDL_Keycode k) {
  // Left, Right, Up and Down for the signed-out screen at 1920x1080.
  static const int destinos[][4] = {
    { NV_LOGIN_F_SERVER, NV_LOGIN_F_REFRESH, NV_LOGIN_F_SERVER, NV_LOGIN_F_TERMS },
    { NV_LOGIN_F_BACK, NV_LOGIN_F_TERMS, NV_LOGIN_F_SERVER, NV_LOGIN_F_BACK },
    { NV_LOGIN_F_SERVER, NV_LOGIN_F_BACK, NV_LOGIN_F_TERMS, NV_LOGIN_F_REFRESH },
    { NV_LOGIN_F_REFRESH, NV_LOGIN_F_TERMS, NV_LOGIN_F_TERMS, NV_LOGIN_F_BACK }
  };
  int dir;
  switch (k) {
    case SDLK_LEFT: dir = 0; break;
    case SDLK_RIGHT: dir = 1; break;
    case SDLK_UP: dir = 2; break;
    case SDLK_DOWN: dir = 3; break;
    default: return 0;
  }
  nvLoginFocarTipo(destinos[nvLoginLimita(nvLoginFoco)][dir]);
  return 1;
}
static void nvLoginQrReiniciar(void) {
  nvLoginQrInicioMs = 0;
  nvLoginQrContando = 0;
  nvLoginQrExpirou = 0;
  nvLoginQrTemUrl = 0;
  nvLoginQrCodigo[0] = 0;
}
static unsigned nvLoginQrRestante(Uint32 agora) {
  unsigned limite = sessao_qr_limite_ms();
  if (!nvLoginQrContando) return limite;
  Uint32 passado = agora - nvLoginQrInicioMs;
  return passado >= limite ? 0 : limite - passado;
}
// Official formatDuration: floor to seconds and print mm:ss.
static void nvLoginQrDuracao(unsigned restanteMs, char *dst, size_t tam) {
  unsigned seg = restanteMs / 1000u;
  snprintf(dst, tam, "%02u:%02u", seg / 60u, seg % 60u);
}
// Official toFriendlyQrError (methods-02:292-333): collapse whitespace,
// match case-insensitively, map known failures to friendly copy, and keep
// any other reason truncated to 160 chars in the unavailable-with-reason
// string. PT source strings (values-pt-br/strings.xml); text.c translates
// the fixed strings, the formatted reason stays PT like other format-built
// session errors in sessao.c.
static void nvLoginNormaliza(const char *s, char *dst, size_t tam, int minusculas) {
  size_t w = 0;
  int espaco = 0;
  dst[0] = 0;
  if (!s) return;
  for (; *s && w + 1 < tam; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { espaco = 1; continue; }
    if (espaco && w) {
      if (w + 1 >= tam) break;
      dst[w++] = ' ';
    }
    espaco = 0;
    if (minusculas && c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
    dst[w++] = (char)c;
  }
  dst[w] = 0;
}
static const char *nvLoginQrErroAmigavel(const char *bruto) {
  static char msg[256];
  char original[256], norm[256];
  nvLoginNormaliza(bruto, original, sizeof original, 0);
  nvLoginNormaliza(bruto, norm, sizeof norm, 1);
  if (!norm[0]) return "QR Code indisponível. Tente atualizar.";
  if (strstr(norm, "qr auth is not configured") ||
      strstr(norm, "missing redirect_base_url configuration") ||
      strstr(norm, "apikey") || strstr(norm, "api key") || strstr(norm, "anon key"))
    return "Selecione as opções do servidor para conectar esta TV antes de gerar um código QR.";
  if (strstr(norm, "invalid tv login redirect base url"))
    return "A URL de redirecionamento do backend QR é inválida.";
  if ((strstr(norm, "start_device_login_session") || strstr(norm, "start_tv_login_session")) &&
      strstr(norm, "could not find the function"))
    return "Falta uma função obrigatória no backend QR.";
  if (strstr(norm, "gen_random_bytes") && strstr(norm, "does not exist"))
    return "Falta uma extensão obrigatória no backend QR.";
  if (strstr(norm, "network") || strstr(norm, "failed to fetch"))
    return "Erro de rede ao gerar o QR.";
  if (strstr(norm, "unsupported method") || strstr(norm, "error response") ||
      strstr(norm, "http 5") || strstr(norm, "http 404") || strstr(norm, "http 405"))
    return "O login por QR está temporariamente indisponível. Tente novamente mais tarde.";
  {
    char razao[176];
    size_t n = strlen(original);
    if (n > 160) snprintf(razao, sizeof razao, "%.*s...", 157, original);
    else snprintf(razao, sizeof razao, "%s", original);
    snprintf(msg, sizeof msg, i18n("QR indisponível: %s"), razao);
  }
  return msg;
}
// Official strings (PT source; text.c translates them).
static const char *nvLoginQrStatus(SesEstado st, int expirou) {
  if (expirou && (st == SES_AGUARDANDO || st == SES_ERRO || st == SES_DESLOGADO))
    return "O QR Code expirou. Gere um novo código.";
  switch (st) {
    case SES_PEDINDO: return "Gerando QR Code…";
    case SES_AGUARDANDO: return sessao_qr_confirmou_pendencia()
      ? "Aguardando aprovação no seu celular…"
      : "Escaneie o QR Code ou digite o código curto no navegador.";
    case SES_TROCANDO: return "Finalizando acesso…";
    case SES_LOGADO: return "Login realizado com sucesso";
    case SES_ERRO:
    case SES_DESLOGADO:
      return nvLoginQrErroAmigavel(sessao_erro());
    default: return "";
  }
}
// sessao.c sets SES_ERRO for both expiry and transport errors; its message is
// the only signal exposed here (it contains "expir" in the shipped locales).
static int nvLoginQrExpirouDe(SesEstado st, const char *erro) {
  return st == SES_ERRO && erro && strstr(erro, "expir") != NULL;
}
// The official screen keeps the rendered QR frame on screen after expiry or a
// polling error; only the status copy changes. A new request clears it.
static int nvLoginQrMostraFrame(int temQr, SesEstado st) {
  return temQr && st != SES_PEDINDO && st != SES_TROCANDO && st != SES_LOGADO;
}
// Official renderQr failure branch (methods-02:172-185): the white frame
// stays and shows the unavailable copy when the QR content is empty or
// cannot be drawn, instead of hiding the frame.
static int nvLoginQrMostraIndisponivel(int temQr, SesEstado st, int valido) {
  return nvLoginQrMostraFrame(temQr, st) && !valido;
}
// Official .qr-actions order: QR has Refresh QR + Back; the custom-server
// email form has only Back (its submit button lives inside the form).
static int nvLoginAcaoTipo(int i) {
  if (modo == LG_EMAIL) return NV_LOGIN_F_BACK;
  return i == 0 ? NV_LOGIN_F_REFRESH : NV_LOGIN_F_BACK;
}
static int nvLoginAcaoN(void) { return modo == LG_EMAIL ? 1 : 2; }
static const char *nvLoginAcaoRotulo(int i) {
  return nvLoginAcaoTipo(i) == NV_LOGIN_F_REFRESH ? "Atualizar QR Code" : "Voltar";
}
#endif

// O e-mail: minusculas (o servidor compara sem caixa), digitos e o que um
// endereco usa. A senha: todo ASCII imprimivel, com espaco — e a senha que a
// pessoa criou no site, nao uma que o app escolhe.
static const char *ALFA_EMAIL = "abcdefghijklmnopqrstuvwxyz0123456789@._-+";
static const char *ALFA_SENHA =
  "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
  " .,_-@!#$%&*+=?/\\:;'\"()[]{}<>^~`|";

static void apagarTexto(char *p, size_t n) { volatile char *v = p; while (n--) *v++ = 0; }

// Quantos botoes a tela do QR tem agora: "Tentar de novo" so existe no erro.
static int qrTemRetry(void) {
  SesEstado st = sessao_estado();
  return st == SES_ERRO || st == SES_DESLOGADO;
}
static int qrN(void) { return nuvem_pronta() ? (qrTemRetry() ? 2 : 1) : 0; }
// Indice do botao "e-mail" na tela do QR.
static int qrEmail(void) { return qrTemRetry() ? 1 : 0; }

static void abrirEmail(void) {
  modo = LG_EMAIL; foco = email[0] ? LE_SENHA : LE_EMAIL; aviso[0] = 0;
}
static void voltarQr(void) {
  modo = LG_QR; focoQr = 0; aviso[0] = 0;
  apagarTexto(senha, sizeof senha);
  if (!sessao_logada() && sessao_estado() != SES_AGUARDANDO &&
      sessao_estado() != SES_PEDINDO && sessao_estado() != SES_EMAIL)
    sessao_login_comecar();
}
#ifdef NV_TPK_NUVIO_HOME
// A new QR flow starts here (email -> QR, Back, server menu): drop the previous
// countdown/expired state so the status line reflects the new request.
static void nvLoginVoltarQr(void) { voltarQr(); nvLoginQrReiniciar(); }
#endif
static void abrirCampo(int c) {
  campoAberto = c;
  if (c == LE_EMAIL) {
    teclado_abrir_com("E-mail", "O e-mail da sua conta Nuvio.", 120, ALFA_EMAIL, email);
    teclado_tipo(TECLADO_TIPO_EMAIL);
  } else {
    // A senha VOLTA para a modal (em pontos): errar uma letra no fim de uma
    // senha longa nao pode obrigar a redigitar tudo no D-pad.
    teclado_abrir_com("Senha", "A senha da sua conta Nuvio. Ela não aparece na tela.", 128, ALFA_SENHA, senha);
    teclado_tipo(TECLADO_TIPO_SENHA);
    teclado_mascarar(!senhaVisivel);
  }
}
static void enviar(void) {
  if (sessao_estado() == SES_EMAIL) return;
  if (!email[0] || !senha[0]) {
#ifdef NV_TPK_NUVIO_HOME
    // Official auth_email_required (values-pt-br/strings.xml:2837).
    snprintf(aviso, sizeof aviso, "%s", "Digite seu e-mail e senha.");
#else
    snprintf(aviso, sizeof aviso, "%s", "Preencha o e-mail e a senha.");
#endif
    foco = email[0] ? LE_SENHA : LE_EMAIL;
    return;
  }
  aviso[0] = 0;
  sessao_login_email(email, senha);
  esperando = sessao_estado() == SES_EMAIL;
  // A senha sai da memoria da tela ja: errada, a pessoa digita de novo.
  apagarTexto(senha, sizeof senha);
}
static void okEmail(void) {
  switch (foco) {
    case LE_EMAIL: case LE_SENHA: abrirCampo(foco); break;
    case LE_MOSTRAR: senhaVisivel = !senhaVisivel; break;
    case LE_ENTRAR: enviar(); break;
    default: voltarQr(); break;
  }
}

// Ponteiro e dedo: o alvo poe o foco; o OK (do ponteiro) faz o resto.
static void ptFocoEmail(int i, int b) { (void)b; if (modo == LG_EMAIL) foco = i; }
static void ptFocoQr(int i, int b) { (void)b; if (modo == LG_QR) focoQr = i; }

static GLuint texQr;
static char   qrDe[512];

// FUNDO (1.7.2): a arte das listras, a mesma familia do splash. A abertura
// dissolve o logo por cima dela (abertura_fundo_fica), entao a tela de login
// nasce do splash sem corte. 1280x720 ampliada: e fundo, nao precisa de mais.
// Carregada no primeiro desenho e solta ao entrar (login_soltar).
static char   fundoCam[600];
static GLuint texFundo;
static int    tentouFundo;

void login_recursos(const char *dirArte) {
  snprintf(fundoCam, sizeof fundoCam, "%s/marcas/login-fundo.jpg", dirArte ? dirArte : ".");
}

static void carregarFundo(void) {
  SDL_Surface *s, *c;
  tentouFundo = 1;
  if (!fundoCam[0]) return;
  s = IMG_Load(fundoCam);
  if (!s) { printf("[login] sem o fundo (%s)\n", fundoCam); return; }
  c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);   // RGBA em bytes
  SDL_FreeSurface(s);
  if (!c) return;
  glGenTextures(1, &texFundo);
  glBindTexture(GL_TEXTURE_2D, texFundo);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, c->w, c->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, c->pixels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  gfx_tex_esquecer(0);   // o gfx guarda a ultima textura ligada
  SDL_FreeSurface(c);
}

int login_fundo_desenhar(float alfa) {
  if (!tentouFundo) carregarFundo();
  if (!texFundo) return 0;
  gfx_tex_aspect_atual = 0.0f;
  gfx_rect((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, texFundo, GFX_TEXTO,
           0, 0, 0, 0.0f, 1, 1, 1, alfa);
  return 1;
}

void login_soltar(void) {
  if (texFundo) { gfx_tex_esquecer(texFundo); glDeleteTextures(1, &texFundo); texFundo = 0; }
  tentouFundo = 0;
}   // conteudo ja desenhado, para nao refazer por quadro

// Sobe o simbolo como textura em vez de desenhar um retangulo por modulo: a
// versao 4 tem 33x33 = 1089 modulos, e mil chamadas de desenho por quadro
// custam mais que a tela inteira.
static void gerarTexQr(const char *texto) {
  if (!texto || !texto[0]) return;
  if (!strcmp(qrDe, texto) && texQr) return;
  if (!qr_textura(&texQr, texto)) { printf("[login] stage=qr class=capacity\n"); return; }
  snprintf(qrDe, sizeof qrDe, "%s", texto);
}

#ifdef NV_TPK_NUVIO_HOME
/* Itens do menu de servidor (methods-01:94-104): modo de login, conectar
   (ou trocar) servidor, usar oficial quando personalizado, e o codigo de
   sincronia (09) — a rota syncCode existe no router oficial sem item de
   menu; a entrada nativa e este menu. */
static int nvLoginServerItens(void) {
  return 3 + (contaextra_personalizado() ? 1 : 0);
}
static const char *nvLoginServerRotulo(int i) {
  int custom = contaextra_personalizado();
  if (i == 0) return modo == LG_EMAIL ? "Entrar com QR Code" : "Faça login com seu e-mail";
  if (i == 1) return custom ? "Conectar a outro servidor" : "Conectar a servidor personalizado";
  if (custom && i == 2) return "Usar servidor oficial";
  return "Código de Sincronia";
}
#endif

void login_iniciar(void) {
#ifdef NV_TPK_NUVIO_HOME
  animBotao = 0.0f;
  pulso = 0.0f;
  modo = LG_QR; foco = LE_EMAIL; focoQr = 0; campoAberto = -1;
  aviso[0] = 0; esperando = 0; senhaVisivel = 0;
  nvLoginZona = NV_LOGIN_Z_MAIN;
  nvLoginFoco = 0;
  nvLoginServerFoco = 0;
  nvLoginServerAberto = 0;
  nvLoginQrReiniciar();
  apagarTexto(senha, sizeof senha);
  if (!sessao_logada()) sessao_login_comecar();
  // Official render(): initial focus is #qr-refresh-btn.
  nvLoginFocarTipo(NV_LOGIN_F_REFRESH);
#else
  animBotao = 0.0f;
  pulso = 0.0f;
  modo = LG_QR; foco = LE_EMAIL; focoQr = 0; campoAberto = -1; aviso[0] = 0; esperando = 0;
  senhaVisivel = 0;
  apagarTexto(senha, sizeof senha);
  // Pedir o codigo JA, sem esperar o OK: a pessoa que acabou de instalar o app
  // nao tem nada para decidir nesta tela, e um botao "entrar" antes do codigo
  // so acrescenta um toque e uns segundos de espera depois dele.
  if (!sessao_logada()) sessao_login_comecar();
#endif
}

#ifdef NV_SHOT_HOOKS
// Capturas (tests/login_shot.c): forca o formulario de e-mail e preenche os
// campos sem passar pelo menu de servidor/teclado.
void login_shot_email(const char *emailTxt, const char *senhaTxt) {
  modo = LG_EMAIL;
  foco = LE_SENHA;
  snprintf(email, sizeof email, "%s", emailTxt ? emailTxt : "");
  apagarTexto(senha, sizeof senha);
  snprintf(senha, sizeof senha, "%s", senhaTxt ? senhaTxt : "");
  senhaVisivel = 0;
  aviso[0] = 0;
}
#endif

void login_evento(const SDL_Event *e) {
#ifdef NV_TPK_NUVIO_HOME
  SDL_Keycode k;
  int ok, voltar;
  if (contaextra_aberto()) { contaextra_evento(e); return; }
  if (teclado_aberto()) { teclado_evento(e); return; }
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  ok = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && !e->key.repeat;
  voltar = k == SDLK_AC_BACK || k == SDLK_ESCAPE || e->key.keysym.scancode == NV_SCANCODE_BACK;

  // Checkpoint 08/09: o menu de servidor tambem abre a rota serverConnection
  // e o codigo de sincronia (contaextra.c). O item de modo segue como antes.
  if (nvLoginServerAberto) {
    int itens = nvLoginServerItens(), custom = contaextra_personalizado();
    if (voltar) { nvLoginServerAberto = 0; nvLoginZona = NV_LOGIN_Z_MAIN; nvLoginFocarTipo(NV_LOGIN_F_SERVER); return; }
    if (k == SDLK_UP) { if (nvLoginServerFoco > 0) nvLoginServerFoco--; }
    else if (k == SDLK_DOWN) { if (nvLoginServerFoco + 1 < itens) nvLoginServerFoco++; }
    else if (ok) {
      int item = nvLoginServerFoco;
      nvLoginServerAberto = 0;
      nvLoginZona = NV_LOGIN_Z_MAIN;
      if (item == 0) {
        if (modo == LG_EMAIL) {
          nvLoginVoltarQr();
          nvLoginFocarTipo(NV_LOGIN_F_REFRESH);
        } else if (nuvem_pronta()) {
          abrirEmail();
          nvLoginFocarTipo(NV_LOGIN_F_EMAIL);
        } else {
          nvLoginFocarTipo(NV_LOGIN_F_SERVER);
        }
      } else if (item == 1) {
        contaextra_abrir(0);
        nvLoginFocarTipo(NV_LOGIN_F_SERVER);
      } else if (custom && item == 2) {
        contaextra_abrir(0);
        contaextra_ir_oficial();
        nvLoginFocarTipo(NV_LOGIN_F_SERVER);
      } else {
        contaextra_abrir(1);
        nvLoginFocarTipo(NV_LOGIN_F_SERVER);
      }
    }
    return;
  }

  if (voltar || (ok && nvLoginTipo() == NV_LOGIN_F_BACK)) {
    // Official leaveAuthScreen (methods-03:146-158, hardware Back at
    // :201-203): Back leaves the auth screen in QR and email modes alike;
    // switching between them is the server menu's login-qr/login-email
    // item (methods-01:89-97), not Back. The native gate has no router
    // stack, so the mapped branch is the onboarding one: exit the app.
    // The non-onboarding Router.back destination has no native equivalent.
    SDL_Event sair = {0};
    sair.type = SDL_QUIT;
    SDL_PushEvent(&sair);
    return;
  }
  if (modo == LG_QR && nvLoginMoverQr(k)) return;
  if (k == SDLK_UP) {
    nvLoginFoco = nvLoginLimita(nvLoginFoco - 1);
    return;
  }
  if (k == SDLK_DOWN) {
    nvLoginFoco = nvLoginLimita(nvLoginFoco + 1);
    return;
  }
  if (modo == LG_EMAIL && k == SDLK_RIGHT && nvLoginTipo() == NV_LOGIN_F_PASSWORD) {
    foco = LE_MOSTRAR;
    return;
  }
  if (modo == LG_EMAIL && k == SDLK_LEFT && foco == LE_MOSTRAR) {
    foco = LE_SENHA;
    return;
  }
  if (!ok) return;

  switch (nvLoginTipo()) {
    case NV_LOGIN_F_SERVER:
      nvLoginServerAberto = 1;
      nvLoginZona = NV_LOGIN_Z_SERVER;
      nvLoginServerFoco = 0;
      return;
    case NV_LOGIN_F_EMAIL:
      foco = LE_EMAIL; abrirCampo(LE_EMAIL); return;
    case NV_LOGIN_F_PASSWORD:
      foco = LE_SENHA; abrirCampo(LE_SENHA); return;
    case NV_LOGIN_F_SUBMIT:
      foco = LE_ENTRAR; enviar();
      // Official render() puts initial focus on #auth-email-input after the
      // required-fields error; the legacy foco stays on the missing field.
      if (aviso[0]) nvLoginFocarTipo(NV_LOGIN_F_EMAIL);
      return;
    case NV_LOGIN_F_REFRESH:
      if (sessao_estado() == SES_AGUARDANDO || sessao_estado() == SES_ERRO ||
          sessao_estado() == SES_DESLOGADO) {
        sessao_qr_atualizar();
        if (sessao_estado() != SES_AGUARDANDO) nvLoginQrReiniciar();
      }
      return;
    case NV_LOGIN_F_TERMS:
      SDL_OpenURL("https://nuvio.tv/terms");
      return;
    default:
      return;
  }
#else
  SDL_Keycode k;
  int ok, voltar;
  if (teclado_aberto()) { teclado_evento(e); return; }
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  ok = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && !e->key.repeat;
  voltar = k == SDLK_AC_BACK || k == SDLK_ESCAPE || e->key.keysym.scancode == NV_SCANCODE_BACK;
  if (modo == LG_EMAIL) {
    if (voltar) { voltarQr(); return; }
    if (sessao_estado() == SES_EMAIL) return;   // esperando o servidor
    // Mostrar fica a direita da senha: cima/baixo pulam ele.
    if (k == SDLK_UP)
      foco = foco == LE_QR ? LE_ENTRAR : foco == LE_ENTRAR ? LE_SENHA : LE_EMAIL;
    else if (k == SDLK_DOWN)
      foco = foco == LE_EMAIL ? LE_SENHA : foco == LE_ENTRAR || foco == LE_QR ? LE_QR : LE_ENTRAR;
    else if (k == SDLK_RIGHT && foco == LE_SENHA) foco = LE_MOSTRAR;
    else if (k == SDLK_LEFT && foco == LE_MOSTRAR) foco = LE_SENHA;
    else if (ok) okEmail();
    return;
  }
  if (k == SDLK_UP && focoQr > 0) focoQr--;
  else if (k == SDLK_DOWN && focoQr + 1 < qrN()) focoQr++;
  else if (ok && qrN()) {
    if (focoQr >= qrN()) focoQr = qrN() - 1;
    if (focoQr == qrEmail()) { abrirEmail(); return; }
    // "Tentar de novo". OK so faz sentido quando ha o que refazer. Com o
    // codigo na tela o unico botao e o do e-mail: reiniciar o fluxo trocaria o
    // codigo que a pessoa acabou de digitar no celular.
    if (sessao_estado() == SES_ERRO || sessao_estado() == SES_DESLOGADO)
      sessao_login_comecar();
  }
#endif
}

void login_atualizar(float dt, Uint32 agora) {
  int i, r;
#ifdef NV_TPK_NUVIO_HOME
  if (contaextra_aberto()) { contaextra_atualizar(dt, agora); return; }
#endif
  sessao_passo((unsigned)agora);
  animBotao = anim_mola(animBotao, 1.0f, dt, NV_MOLA_FOCO);
  pulso += dt;
  teclado_atualizar(dt, agora);
  r = teclado_resultado();
  if (r != TECLADO_NADA && campoAberto >= 0) {
    int seguir = 0;
    if (campoAberto == LE_SENHA) senhaVisivel = !teclado_mascarado();
    if (r == TECLADO_PRONTO) {
      // PRONTO/ENTER AVANCA (#216): do e-mail direto para a senha, da senha
      // para Entrar. So com o controle, sao dois OK a menos.
      if (campoAberto == LE_EMAIL) {
        snprintf(email, sizeof email, "%s", teclado_texto());
        foco = LE_SENHA;
        seguir = 1;
      } else {
        snprintf(senha, sizeof senha, "%s", teclado_texto());
        foco = LE_ENTRAR;
      }
      aviso[0] = 0;
    }
    teclado_esquecer();
    campoAberto = -1;
    if (seguir) abrirCampo(LE_SENHA);
  }
  // Falhou: o foco vai para onde a pessoa conserta.
  // (O estado muda no fio do pedido, entre quadros: por isso a bandeira.)
  if (esperando && sessao_estado() != SES_EMAIL) {
    esperando = 0;
    if (modo == LG_EMAIL && !sessao_logada()) foco = LE_SENHA;
#ifdef NV_TPK_NUVIO_HOME
    // Official render() after a failed submit starts at #auth-email-input.
    if (modo == LG_EMAIL && !sessao_logada()) nvLoginFocarTipo(NV_LOGIN_F_EMAIL);
#endif
  }
  if (focoQr >= qrN() && qrN()) focoQr = qrN() - 1;
#ifdef NV_TPK_NUVIO_HOME
  {
    SesEstado st = sessao_estado();
    if (st == SES_AGUARDANDO && sessao_url_login()[0]) {
      nvLoginQrTemUrl = 1;
      if (sessao_qr_codigo_curto()[0])
        snprintf(nvLoginQrCodigo, sizeof nvLoginQrCodigo, "%s", sessao_qr_codigo_curto());
      if (!nvLoginQrContando) { nvLoginQrContando = 1; nvLoginQrInicioMs = agora; }
      if (nvLoginQrRestante(agora) == 0) nvLoginQrExpirou = 1;
    } else if (st == SES_PEDINDO || st == SES_TROCANDO || st == SES_LOGADO) {
      nvLoginQrReiniciar();
    }
    if (!nvLoginServerAberto) nvLoginFoco = nvLoginLimita(nvLoginFoco);
  }
#endif
  for (i = 0; i < LE_N; i++)
    animFoco[i] = anim_mola(animFoco[i], modo == LG_EMAIL && foco == i && !teclado_aberto() ? 1.0f : 0.0f,
                            dt, NV_MOLA_FOCO);
  for (i = 0; i < 2; i++)
    animFocoQr[i] = anim_mola(animFocoQr[i], modo == LG_QR && focoQr == i ? 1.0f : 0.0f, dt, NV_MOLA_FOCO);
}

// Pilula de botao: cheia e clara no foco, vidro discreto fora dele.
static void pilula(float cx, float y, float w, const char *rot, float k, float alpha,
                   PonteiroFn focar, int i) {
  GfxRect pill = { cx - w * 0.5f, y, w, LG_PILL_H };
  TxtLinha t;
  int tom = k >= 0.5f ? 24 : 236;
  gfx_cor(pill, NV_RAIO_PILL, 1.0f, 1.0f, 1.0f, anim_mistura(0.12f, 0.92f, k) * alpha);
  t = txt_linha_corta(TXT_BODY, rot, tom, tom, tom + 2 > 255 ? 255 : tom + 2, 255, w - 48.0f);
  txt_desenhar_alpha(t, cx - t.w * 0.5f, y + (LG_PILL_H - t.h) * 0.5f, alpha);
  if (focar) ponteiro_alvo(pill.x, pill.y, pill.w, pill.h, focar, NULL, i, 0);
}

static void linhaCentrada(TxtEstilo est, const char *s, int r, int g, int b,
                          float y, float alpha) {
  TxtLinha l = txt_linha_corta(est, s, r, g, b, 255, LG_BLOCO_W);
  txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, y, alpha);
}
static float tituloLogin(float y) {
#ifdef NV_TOUCH_UI
  const char *s = i18n("Entrar na sua conta");
  if (NV_TELA_H > NV_TELA_W && txt_largura(TXT_TITULO1, s) > LG_BLOCO_W)
    return txt_bloco_corta(TXT_TITULO1, s, 255, 255, 255,
                          (NV_TELA_W - LG_BLOCO_W) * 0.5f, y, LG_BLOCO_W,
                          86.0f, 1.0f, 2) + 42.0f;
#endif
  linhaCentrada(TXT_TITULO1, "Entrar na sua conta", 255, 255, 255, y, 1.0f);
  return 118.0f;
}

// Campo da tela de e-mail: rotulo em cima, caixa com o valor (ou pontos).
static void campo(float y, int i, const char *rotulo, const char *valor, int oculto) {
  float x = (NV_TELA_W - LG_CAMPO_W) * 0.5f, k = animFoco[i];
  GfxRect cx = { x, y + 42.0f, LG_CAMPO_W, LG_CAMPO_H };
  float ar, ag, ab;
  TxtLinha r = txt_linha(TXT_CAPTION, rotulo, 176, 178, 186, 255);
  txt_desenhar_alpha(r, x + 4.0f, y, 1.0f);
  ajustes_acento(&ar, &ag, &ab);
  gfx_cor(cx, NV_RAIO_CARD, 1.0f, 1.0f, 1.0f, anim_mistura(0.07f, 0.13f, k));
  if (k > 0.01f)
    gfx_vidro_aro((GfxRect){ cx.x - 6, cx.y - 6, cx.w + 12, cx.h + 12 }, NV_RAIO_CARD, 2.5f,
                  ar, ag, ab, 0.95f * k);
  ponteiro_alvo(cx.x, y, cx.w, cx.h + 42.0f, ptFocoEmail, NULL, i, 0);
  if (valor[0]) {
    char pontos[TECLADO_LONGO * 3 + 1];
    TxtLinha t;
    float larg = cx.w - 48.0f - (i == LE_SENHA ? LG_MOSTRAR_W + 12.0f : 0.0f);
    if (oculto) {
      size_t j, n = strlen(valor);
      for (j = 0; j < n && j < TECLADO_LONGO; j++) memcpy(pontos + j * 3, "\xE2\x80\xA2", 3);
      pontos[j * 3] = 0;
    }
    // O valor e da pessoa; txt_linha procura traducao, e um e-mail nunca casa.
    t = txt_linha(TXT_HEADLINE, oculto ? pontos : valor, 240, 242, 248, 255);
    gfx_recorte(cx.x + 24.0f, cx.y, larg, cx.h);
    txt_desenhar_alpha(t, cx.x + 24.0f - (t.w > larg ? t.w - larg : 0.0f),
                       cx.y + (cx.h - t.h) * 0.5f, 1.0f);
    gfx_sem_recorte();
  }
}

static void desenharEmail(float y, Uint32 agora) {
  SesEstado st = sessao_estado();
  const char *falha = sessao_erro_email();
  (void)agora;
  linhaCentrada(TXT_BODY, "Use o e-mail e a senha da sua conta Nuvio.", 176, 178, 186, y, 1.0f);
  y += 84.0f;
  campo(y, LE_EMAIL, "E-mail", email, 0);
  y += 42.0f + LG_CAMPO_H + 30.0f;
  campo(y, LE_SENHA, "Senha", senha, !senhaVisivel);
  // MOSTRAR/OCULTAR dentro do campo, a direita (como nos sites).
  { float x = (NV_TELA_W + LG_CAMPO_W) * 0.5f - LG_MOSTRAR_W - 12.0f;
    float yb = y + 42.0f + (LG_CAMPO_H - 60.0f) * 0.5f, k = animFoco[LE_MOSTRAR];
    GfxRect b = { x, yb, LG_MOSTRAR_W, 60.0f };
    int tom = k >= 0.5f ? 24 : 220;
    TxtLinha t = txt_linha(TXT_CAPTION, senhaVisivel ? "Ocultar" : "Mostrar", tom, tom, tom, 255);
    gfx_cor(b, NV_RAIO_PILL, 1.0f, 1.0f, 1.0f, anim_mistura(0.10f, 0.92f, k));
    txt_desenhar_alpha(t, b.x + (b.w - t.w) * 0.5f, b.y + (b.h - t.h) * 0.5f, 1.0f);
    ponteiro_alvo(b.x, b.y, b.w, b.h, ptFocoEmail, NULL, LE_MOSTRAR, 0); }
  y += 42.0f + LG_CAMPO_H + 48.0f;
  pilula(NV_TELA_W * 0.5f, y, LG_EMAIL_PILL_W, st == SES_EMAIL ? "Entrando…" : "Entrar",
         animFoco[LE_ENTRAR], 1.0f, ptFocoEmail, LE_ENTRAR);
  y += LG_PILL_H + 24.0f;
  pilula(NV_TELA_W * 0.5f, y, LG_EMAIL_PILL_W, "Usar o código QR",
         animFoco[LE_QR], 1.0f, ptFocoEmail, LE_QR);
  y += LG_PILL_H + 36.0f;
  if (aviso[0]) linhaCentrada(TXT_BODY, aviso, 236, 108, 108, y, 1.0f);
  else if (st != SES_EMAIL && falha[0]) {
    // Ja vem traduzida de sessao.c (formato com i18n): nao passa de novo.
    TxtLinha l = txt_linha_corta(TXT_BODY, falha, 236, 108, 108, 255, LG_BLOCO_W);
    txt_desenhar_alpha(l, (NV_TELA_W - l.w) * 0.5f, y, 1.0f);
  }
}

#ifdef NV_TPK_NUVIO_HOME
static int nvLoginFocado(int tipo) { return !nvLoginServerAberto && nvLoginTipo() == tipo; }

static float nvLoginCardX(void) {
  float disponivel = NV_TELA_W - 2.0f * NV_LOGIN_LAYOUT_PAD - NV_LOGIN_LAYOUT_GAP;
  float esquerda = disponivel * 0.45f;
  float direita = disponivel - esquerda;
  float largura = direita < NV_LOGIN_CARD_W ? direita : NV_LOGIN_CARD_W;
  return NV_LOGIN_LAYOUT_PAD + esquerda + NV_LOGIN_LAYOUT_GAP + (direita - largura) * 0.5f;
}
static float nvLoginCardW(void) {
  float disponivel = NV_TELA_W - 2.0f * NV_LOGIN_LAYOUT_PAD - NV_LOGIN_LAYOUT_GAP;
  float direita = disponivel * 0.55f;
  return direita < NV_LOGIN_CARD_W ? direita : NV_LOGIN_CARD_W;
}
// gfx_cor takes the radius as a fraction of the rect height.
static float nvLoginRaio(float px, float h) { return h > 0.0f ? px / h : 0.0f; }

// One centred line; returns its line-box height so callers can stack the card
// with the CSS line-height, not the glyph texture height.
static float nvLoginLinha(TxtEstilo est, const char *s, int r, int g, int b,
                          float cx, float y, float maxW, float altura) {
  TxtLinha t = txt_linha_corta(est, s, r, g, b, 255, maxW);
  if (altura <= 0.0f) altura = (float)t.h;
  txt_desenhar_alpha(t, cx - t.w * 0.5f, y + (altura - t.h) * 0.5f, 1.0f);
  return altura;
}
// Centred wrapped block, used by the description and the status card. The
// tokenizer drives both measuring and drawing so the two cannot disagree.
static float nvLoginBloco(TxtEstilo est, const char *s, int r, int g, int b,
                          float cx, float y, float larg, float leading,
                          int desenhar, int maxLinhas) {
  char linha[512];
  size_t n = 0;
  const char *p = s;
  int linhas = 0;
  if (!s || !s[0]) return 0.0f;
  // Tokenize the translated text, not the PT source: in EN the words are
  // longer and the wrap points move.
  s = i18n(s);
  p = s;
  while (*p) {
    size_t tok;
    char cand[512];
    if (*p == ' ') { p++; continue; }
    if (maxLinhas > 0 && linhas >= maxLinhas) break;
    tok = txt_token_tam(p);
    if (!tok) break;
    if (n) snprintf(cand, sizeof cand, "%.*s %.*s", (int)n, linha, (int)tok, p);
    else snprintf(cand, sizeof cand, "%.*s", (int)tok, p);
    if (n && txt_largura(est, cand) > larg) {
      TxtLinha t = txt_linha(est, linha, r, g, b, 255);
      if (desenhar) txt_desenhar_alpha(t, cx - t.w * 0.5f,
                                       y + (leading - t.h) * 0.5f, 1.0f);
      y += leading;
      linhas++;
      n = 0;
      linha[0] = 0;
      continue;
    }
    snprintf(linha, sizeof linha, "%s", cand);
    n = strlen(linha);
    p += tok;
    while (*p == ' ') p++;
  }
  if (n) {
    TxtLinha t = txt_linha(est, linha, r, g, b, 255);
    if (desenhar) txt_desenhar_alpha(t, cx - t.w * 0.5f,
                                     y + (leading - t.h) * 0.5f, 1.0f);
    linhas++;
  }
  if (!linhas) return 0.0f;
  return (float)linhas * leading;
}
static void nvLoginBotao(float x, float y, float w, const char *rot, int focado, float a) {
  // .qr-action-btn.focused { transform: scale(1.04); }
  float esc = focado ? 1.04f : 1.0f;
  GfxRect r = { x + w * (1.0f - esc) * 0.5f,
                y + NV_LOGIN_ACTION_H * (1.0f - esc) * 0.5f,
                w * esc, NV_LOGIN_ACTION_H * esc };
  TxtLinha t;
  // .qr-action-btn: --card-bg normally, white with black text when focused.
  gfx_cor(r, 0.5f, focado ? 1.0f : NV_LOGIN_PANEL_BG,
          focado ? 1.0f : NV_LOGIN_PANEL_BG, focado ? 1.0f : NV_LOGIN_PANEL_BG, a);
  t = txt_linha_corta(TXT_V2_LN, rot, focado ? 0 : 255, focado ? 0 : 255,
                      focado ? 0 : 255, 255, w - 64.0f);
  txt_desenhar_alpha(t, x + (w - t.w) * 0.5f, y + (NV_LOGIN_ACTION_H - t.h) * 0.5f, a);
}
static float nvLoginCampo(float x, float y, float w, int tipo, const char *rot,
                          const char *valor, int oculto) {
  int focado = nvLoginFocado(tipo);
  TxtLinha label = txt_linha(TXT_G18R, rot, 179, 179, 179, 255);
  float iy;
  GfxRect r;
  txt_desenhar_alpha(label, x, y, 1.0f);
  iy = y + label.h + 6.0f;
  r = (GfxRect){ x, iy, w, NV_LOGIN_INPUT_H };
  // .qr-auth-input: 2px #333 border, #101010; focused: #f5f5f5 + white fill.
  gfx_cor((GfxRect){ r.x - 2.0f, r.y - 2.0f, r.w + 4.0f, r.h + 4.0f },
          nvLoginRaio(18.0f, r.h + 4.0f), focado ? 245.0f / 255.0f : NV_LOGIN_BORDER,
          focado ? 245.0f / 255.0f : NV_LOGIN_BORDER,
          focado ? 245.0f / 255.0f : NV_LOGIN_BORDER, 1.0f);
  gfx_cor(r, nvLoginRaio(16.0f, r.h), focado ? 1.0f : NV_LOGIN_INPUT_BG,
          focado ? 1.0f : NV_LOGIN_INPUT_BG, focado ? 1.0f : NV_LOGIN_INPUT_BG, 1.0f);
  if (valor && valor[0]) {
    char pontos[TECLADO_LONGO * 3 + 1];
    const char *texto = valor;
    TxtLinha t;
    if (oculto) {
      size_t i, n = strlen(valor);
      for (i = 0; i < n && i < TECLADO_LONGO; i++) memcpy(pontos + i * 3, "\xE2\x80\xA2", 3);
      pontos[i * 3] = 0; texto = pontos;
    }
    t = txt_linha_corta(TXT_CAPTION, texto, focado ? 17 : 255, focado ? 17 : 255,
                        focado ? 17 : 255, 255, w - 40.0f);
    txt_desenhar_alpha(t, x + 20.0f, r.y + (r.h - t.h) * 0.5f, 1.0f);
  } else {
    // Placeholder oficial (auth_email_placeholder/_password_placeholder):
    // rgba(255,255,255,.46) sem foco, rgba(0,0,0,.46) sobre o fill focado.
    const char *ph = tipo == NV_LOGIN_F_PASSWORD ? i18n("Senha")
                                                  : i18n("Endereço de e-mail");
    int tom = focado ? 132 : 117;
    TxtLinha t = txt_linha_corta(TXT_CAPTION, ph, tom, tom, tom, 255, w - 40.0f);
    txt_desenhar_alpha(t, x + 20.0f, r.y + (r.h - t.h) * 0.5f, 1.0f);
  }
  return (iy + NV_LOGIN_INPUT_H) - y;
}
static float nvLoginStatus(float cx, float w, float y, const char *texto, float leading) {
  GfxRect r;
  float h;
  if (!texto || !texto[0]) return 0.0f;
  // .qr-status (components-01.css:187-202) has no line clamp: it wraps
  // freely, so long errors stay fully readable instead of truncating.
  h = nvLoginBloco(TXT_CAPTION, texto, 179, 179, 179, cx, 0.0f,
                   w - 2.0f * NV_LOGIN_STATUS_PAD_H, leading, 0, 0);
  if (h <= 0.0f) return 0.0f;
  r = (GfxRect){ cx - w * 0.5f, y, w, h + 2.0f * NV_LOGIN_STATUS_PAD_V };
  // .qr-status: 100% width, 1px rgb(51 51 51 / .35), --card-bg, 24px radius.
  gfx_cor((GfxRect){ r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f },
          nvLoginRaio(NV_LOGIN_STATUS_RAIO + 1.0f, r.h + 2.0f),
          NV_LOGIN_BORDER, NV_LOGIN_BORDER, NV_LOGIN_BORDER, 0.35f);
  gfx_cor(r, nvLoginRaio(NV_LOGIN_STATUS_RAIO, r.h),
          NV_LOGIN_PANEL_BG, NV_LOGIN_PANEL_BG, NV_LOGIN_PANEL_BG, 1.0f);
  nvLoginBloco(TXT_CAPTION, texto, 179, 179, 179, cx,
               r.y + NV_LOGIN_STATUS_PAD_V, w - 2.0f * NV_LOGIN_STATUS_PAD_H,
               leading, 1, 0);
  return r.h;
}
// .qr-terms: 15px secondary copy with a white underlined Terms link.
static void nvLoginTermos(float cx, float y, float lh) {
  TxtLinha a = txt_linha(TXT_ILHA_HORA, "Ao se cadastrar ou entrar, você concorda com os",
                         179, 179, 179, 255);
  TxtLinha b = txt_linha(TXT_MINI, "Termos", 255, 255, 255, 255);
  float gap = 6.0f;
  float total = a.w + gap + b.w;
  float x = cx - total * 0.5f;
  float ty = y + (lh - a.h) * 0.5f;
  txt_desenhar_alpha(a, x, ty, 1.0f);
  txt_desenhar_alpha(b, x + a.w + gap, ty, 1.0f);
  gfx_cor((GfxRect){ x + a.w + gap, ty + b.h - 1.0f, b.w, 1.0f }, 0.0f,
          1.0f, 1.0f, 1.0f, 0.8f);
}
// .qr-actions: one horizontal centred row, gap 18, 78px pills, 32px padding.
static void nvLoginAcoes(float cx, float y, SesEstado st) {
  int n = nvLoginAcaoN(), i;
  float w[2], total = 0.0f, x;
  for (i = 0; i < n; i++) {
    w[i] = (float)txt_largura(TXT_V2_LN, nvLoginAcaoRotulo(i)) + 64.0f;
    total += w[i];
  }
  if (n > 1) total += 18.0f * (n - 1);
  x = cx - total * 0.5f;
  for (i = 0; i < n; i++) {
    int tipo = nvLoginAcaoTipo(i);
    float a = tipo == NV_LOGIN_F_REFRESH && st == SES_PEDINDO ? 0.55f : 1.0f;
    nvLoginBotao(x, y, w[i], nvLoginAcaoRotulo(i), nvLoginFocado(tipo), a);
    x += w[i] + 18.0f;
  }
}
// .qr-left-panel: wordmark 100px, 34px gap, 52px title, 24px gap, 30px copy.
static void nvLoginPainelEsquerdo(float x, float w) {
  const char *titulo = "Entrar com QR Code";
  const char *desc = modo == LG_EMAIL
    ? "Entre diretamente com a conta do seu servidor self‑hosted."
    : "Use o celular para entrar. Login rápido com QR.";
  const char *caminho = logoapp_caminho(LOGO_CLASSICO, LOGO_F_HORIZONTAL);
  float wmH = 100.0f, wmW = wmH * (800.0f / 254.0f);
  float cx = x + w * 0.5f;
  TxtLinha t;
  float descH, total, y, tituloH = 59.28f;
  if (wmW > w * 0.85f) { wmW = w * 0.85f; wmH = wmW * (254.0f / 800.0f); }
  t = txt_linha_corta(TXT_G52B, titulo, 255, 255, 255, 255, 700.0f);
  descH = nvLoginBloco(TXT_SINOPSE_30, desc, 179, 179, 179, cx, 0.0f, 700.0f, 45.0f, 0, 0);
  total = wmH + 34.0f + tituloH + 24.0f + descH;
  y = (NV_TELA_H - total) * 0.5f;
  { GLuint marca = caminho ? tex_obter_larg_qualquer(caminho, wmW) : 0;
    if (marca) {
      gfx_tex_aspect_atual = 0.0f;
      gfx_rect((GfxRect){ cx - wmW * 0.5f, y, wmW, wmH }, marca, GFX_TEXTO,
               0, 0, 0, 0.0f, 1, 1, 1, 1.0f);
    } }
  y += wmH + 34.0f;
  txt_desenhar_alpha(t, cx - t.w * 0.5f, y + (tituloH - t.h) * 0.5f, 1.0f);
  y += tituloH + 24.0f;
  nvLoginBloco(TXT_SINOPSE_30, desc, 179, 179, 179, cx, y, 700.0f, 45.0f, 1, 0);
}
// .qr-server-menu: 380px, #1a1a1a, 18px radius, 14px padding.
static void nvLoginServidorMenu(void) {
  float mx = NV_LOGIN_LAYOUT_PAD, my = 96.0f, mw = 380.0f;
  const float pad = 14.0f;
  TxtLinha titulo = txt_linha(TXT_G18R, "Opções de servidor", 179, 179, 179, 255);
  float tituloH = 21.6f;
  int n = nvLoginServerItens(), i;
  float mh = pad + 8.0f + tituloH + 12.0f + n * 64.0f + (n - 1) * 8.0f + pad;
  gfx_cor((GfxRect){ mx - 1.0f, my - 1.0f, mw + 2.0f, mh + 2.0f },
          nvLoginRaio(19.0f, mh + 2.0f), NV_LOGIN_BORDER, NV_LOGIN_BORDER,
          NV_LOGIN_BORDER, 1.0f);
  gfx_cor((GfxRect){ mx, my, mw, mh }, nvLoginRaio(18.0f, mh),
          26.0f / 255.0f, 26.0f / 255.0f, 26.0f / 255.0f, 1.0f);
  txt_desenhar_alpha(titulo, mx + pad + 14.0f,
                     my + pad + 8.0f + (tituloH - titulo.h) * 0.5f, 1.0f);
  for (i = 0; i < n; i++) {
    GfxRect item = { mx + pad, my + pad + 8.0f + tituloH + 12.0f + i * 72.0f,
                     mw - 2.0f * pad, 64.0f };
    int focado = nvLoginZona == NV_LOGIN_Z_SERVER && nvLoginServerFoco == i;
    if (focado) gfx_cor(item, nvLoginRaio(12.0f, 64.0f), 1.0f, 1.0f, 1.0f, 1.0f);
    { TxtLinha t = txt_linha_corta(TXT_CAPTION2,
        nvLoginServerRotulo(i),
        focado ? 17 : 255, focado ? 17 : 255, focado ? 17 : 255, 255, item.w - 32.0f);
      txt_desenhar_alpha(t, item.x + 16.0f, item.y + (64.0f - t.h) * 0.5f, 1.0f); }
  }
}
static void loginNuvioDesenhar(Uint32 agora) {
  SesEstado st = sessao_estado();
  float cardX = nvLoginCardX(), cardW = nvLoginCardW();
  float cardH = NV_LOGIN_CARD_H, cardY;
  float leftW = (NV_TELA_W - 2.0f * NV_LOGIN_LAYOUT_PAD - NV_LOGIN_LAYOUT_GAP) * 0.45f;
  float cx = cardX + cardW * 0.5f;
  float x = cardX + NV_LOGIN_CARD_PAD_X;
  float w = cardW - 2.0f * NV_LOGIN_CARD_PAD_X;
  float hTitle = 56.0f, hSubtitle = 29.7f, hInstruction = 27.0f;
  float hManual = 24.3f, hCode = 31.9f, hExpiry = 24.3f;
  float hQr = NV_LOGIN_QR_LADO, hStatusLine = 29.7f, hTerms = 20.25f;
  const char *msg = NULL;
  float y, yActions;
  if (cardH > NV_TELA_H - 72.0f) cardH = NV_TELA_H - 72.0f;
  cardY = (NV_TELA_H - cardH) * 0.5f;
  yActions = cardY + cardH - NV_LOGIN_CARD_PAD_BOTTOM - NV_LOGIN_ACTION_H - 1.0f;
  if (modo == LG_QR) {
    int expirou = nvLoginQrExpirou || nvLoginQrExpirouDe(st, sessao_erro());
    msg = !nuvem_pronta() ? "Este pacote foi montado sem servidor."
                         : nvLoginQrStatus(st, expirou);
    if (nvLoginQrMostraFrame(nvLoginQrTemUrl, st)) {
      // The official card is a flex column. Copy and the QR frame share the
      // available height while the frame's white padding stays 18px.
      float hHeader = hTitle + hSubtitle + NV_LOGIN_GAP;
      float hStatus = nvLoginBloco(TXT_CAPTION, msg, 179, 179, 179, cx, 0.0f,
                                   w - 2.0f * NV_LOGIN_STATUS_PAD_H, hStatusLine, 0, 0);
      float flex = hHeader + hInstruction + hQr - 2.0f * NV_LOGIN_QR_PAD +
                   hManual + hCode + hExpiry + hStatus + hTerms + NV_LOGIN_ACTION_H;
      float fixo = 2.0f * (NV_LOGIN_QR_PAD + NV_LOGIN_STATUS_PAD_V) +
                   2.0f + 4.0f + 22.0f + 8.0f * NV_LOGIN_GAP;
      float livre = cardH - NV_LOGIN_CARD_PAD_TOP - NV_LOGIN_CARD_PAD_BOTTOM - 2.0f;
      float escala = fminf(1.0f, (livre - fixo) / flex);
      float cabecalho = (hHeader * escala - NV_LOGIN_GAP) / (hTitle + hSubtitle);
      hTitle *= cabecalho;
      hSubtitle *= cabecalho;
      hInstruction *= escala;
      hManual *= escala;
      hCode *= escala;
      hExpiry *= escala;
      hStatusLine *= escala;
      hTerms *= escala;
      hQr = (hQr - 2.0f * NV_LOGIN_QR_PAD) * escala + 2.0f * NV_LOGIN_QR_PAD;
      yActions += (1.0f - escala) * NV_LOGIN_ACTION_H * 0.5f;
    }
  }

  // .qr-layout background: solid #0d0d0d, no legacy wallpaper.
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f,
          NV_LOGIN_BG, NV_LOGIN_BG, NV_LOGIN_BG, 1.0f);
  ponteiro_camada();
  ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);

  // .qr-server-menu-trigger: 58px circle at 48/28, dark glass with ⋮.
  { float cxMenu = NV_LOGIN_LAYOUT_PAD + NV_LOGIN_SERVER_D * 0.5f;
    float cyMenu = 28.0f + NV_LOGIN_SERVER_D * 0.5f;
    int f = nvLoginFocado(NV_LOGIN_F_SERVER);
    float lado = NV_LOGIN_SERVER_D * (f ? 1.08f : 1.0f);
    float tom = f ? NV_LOGIN_CARD_BG : 179.0f / 255.0f;
    GfxRect b = { cxMenu - lado * 0.5f, cyMenu - lado * 0.5f, lado, lado };
    gfx_cor(b, 0.5f, 1.0f, 1.0f, 1.0f, f ? 1.0f : 0.14f);
    gfx_cor((GfxRect){ b.x + 1.0f, b.y + 1.0f, b.w - 2.0f, b.h - 2.0f },
            0.5f, f ? 1.0f : 17.0f / 255.0f,
            f ? 1.0f : 17.0f / 255.0f, f ? 1.0f : 17.0f / 255.0f,
            1.0f);
    // Draw the vertical ellipsis directly. The bundled TV font omits U+22EE.
    for (int i = -1; i <= 1; i++) {
      gfx_cor((GfxRect){ cxMenu - 2.0f, cyMenu + 11.0f * i - 2.0f, 4.0f, 4.0f },
              0.0f, tom, tom, tom, 1.0f);
    }
  }

  nvLoginPainelEsquerdo(NV_LOGIN_LAYOUT_PAD, leftW);

  // .qr-card: 876x852 cap, #111, 1px rgb(51 51 51 / .5), 22px radius.
  gfx_cor((GfxRect){ cardX - 1.0f, cardY - 1.0f, cardW + 2.0f, cardH + 2.0f },
          nvLoginRaio(23.0f, cardH + 2.0f), NV_LOGIN_BORDER, NV_LOGIN_BORDER,
          NV_LOGIN_BORDER, 0.5f);
  gfx_cor((GfxRect){ cardX, cardY, cardW, cardH }, nvLoginRaio(22.0f, cardH),
          NV_LOGIN_CARD_BG, NV_LOGIN_CARD_BG, NV_LOGIN_CARD_BG, 1.0f);

  y = cardY + NV_LOGIN_CARD_PAD_TOP + 1.0f;
  y += nvLoginLinha(TXT_LOGIN_CARD, "Login da Conta", 255, 255, 255,
                    cx, y, w, hTitle) + NV_LOGIN_GAP;
  { const char *sub = modo == LG_EMAIL
      ? "Digite seu e-mail e senha para continuar."
      : "Escaneie o QR Code ou digite o código curto no navegador.";
    y += nvLoginLinha(TXT_CAPTION, sub, 179, 179, 179, cx, y, w, hSubtitle) + NV_LOGIN_GAP;
    y += nvLoginLinha(TXT_AJ_SUB, sub, 179, 179, 179, cx, y, w, hInstruction) + NV_LOGIN_GAP; }

  if (modo == LG_EMAIL) {
    float fy = y, fx = cx - NV_LOGIN_FORM_W * 0.5f;
    fy += nvLoginCampo(fx, fy, NV_LOGIN_FORM_W, NV_LOGIN_F_EMAIL, "E-mail", email, 0)
          + 10.0f;
    fy += nvLoginCampo(fx, fy, NV_LOGIN_FORM_W, NV_LOGIN_F_PASSWORD, "Senha", senha,
                       !senhaVisivel) + 10.0f;
    nvLoginBotao(fx, fy, NV_LOGIN_FORM_W,
                 st == SES_EMAIL ? "Entrando…" : "Entrar",
                 nvLoginFocado(NV_LOGIN_F_SUBMIT), st == SES_EMAIL ? 0.55f : 1.0f);
    fy += NV_LOGIN_ACTION_H + 8.0f;
    if (aviso[0] || (st != SES_EMAIL && sessao_erro_email()[0])) {
      const char *msg = aviso[0] ? aviso : sessao_erro_email();
      // .qr-login-error: 18px #ff8a80.
      fy += nvLoginBloco(TXT_G18R, msg, 255, 138, 128, cx, fy, w, 24.0f, 1, 2);
    }
    y = fy + NV_LOGIN_GAP;
  } else {
    const char *url = sessao_url_login();
    if (nvLoginQrTemUrl) gerarTexQr(url);
    int qrValido = nvLoginQrMostraFrame(nvLoginQrTemUrl, st) &&
                   texQr && url[0] && !strcmp(qrDe, url);
    int qrIndisponivel = nvLoginQrMostraIndisponivel(nvLoginQrTemUrl, st, qrValido);
    // A falha ao GERAR o codigo (PEDINDO -> ERRO sem URL) tambem mantem o
    // quadro branco vazio na tela: o clearQr oficial so esvazia o frame,
    // nunca o remove (methods-02:145,197-207).
    int qrQuadroErro = st == SES_ERRO || st == SES_DESLOGADO;
    if (qrValido || qrIndisponivel || st == SES_PEDINDO || qrQuadroErro) {
      GfxRect frame = { cx - NV_LOGIN_QR_LADO * 0.5f, y, NV_LOGIN_QR_LADO, hQr };
      float cont = hQr - 2.0f * NV_LOGIN_QR_PAD;
      GfxRect r = { cx - cont * 0.5f, frame.y + NV_LOGIN_QR_PAD, cont, cont };
      gfx_cor(frame, nvLoginRaio(NV_LOGIN_QR_PAD, hQr), 1.0f, 1.0f, 1.0f, 1.0f);
      y += hQr + NV_LOGIN_GAP;
      if (qrValido) {
        gfx_tex_aspect_atual = 0.0f;
        gfx_rect(r, texQr, GFX_SNAP, 0, 0, 0, 0, 0, 0, 0, 1.0f);
      } else if (qrIndisponivel) {
        // .qr-code-unavailable (components-02.css:31-36): #333, 18px,
        // centred inside the white frame (methods-02:172-185).
        float larg = hQr - 2.0f * NV_LOGIN_QR_PAD;
        float bloco = nvLoginBloco(TXT_G18R, "QR Code indisponível. Tente atualizar.",
                                   51, 51, 51, cx, 0.0f, larg, 24.3f, 0, 0);
        float yTexto = frame.y + (bloco > 0.0f ? (hQr - bloco) * 0.5f : NV_LOGIN_QR_PAD);
        nvLoginBloco(TXT_G18R, "QR Code indisponível. Tente atualizar.",
                     51, 51, 51, cx, yTexto, larg, 24.3f, 1, 0);
      }
    }
    if (qrValido) {
      if (nvLoginQrCodigo[0]) {
        // Official manualInstruction (methods-02:186-191): the server's
        // verificationUri with scheme and trailing slashes stripped,
        // shown only when there is a code to type.
        char manual[416];
        snprintf(manual, sizeof manual, "%s", sessao_qr_url_manual());
        {
          char *sep = strstr(manual, "://");
          size_t nm;
          if (sep && sep - manual <= 5)
            memmove(manual, sep + 3, strlen(sep + 3) + 1);
          nm = strlen(manual);
          while (nm && manual[nm - 1] == '/') manual[--nm] = 0;
        }
        if (manual[0]) {
          char linhaManual[440];
          snprintf(linhaManual, sizeof linhaManual, i18n("Ou acesse %s e digite"), manual);
          y += nvLoginLinha(TXT_G18R, linhaManual,
                            179, 179, 179, cx, y, w, hManual) + NV_LOGIN_GAP;
        }
        { char linha[96];
          snprintf(linha, sizeof linha, i18n("Código: %s"), nvLoginQrCodigo);
          y += nvLoginLinha(TXT_G22M, linha, 255, 255, 255, cx, y, w, hCode)
               + NV_LOGIN_GAP; }
      }
      { char dur[16], linha[64];
        int expiradoAgora = nvLoginQrExpirou || nvLoginQrExpirouDe(st, sessao_erro());
        nvLoginQrDuracao(expiradoAgora ? 0 : nvLoginQrRestante(agora), dur, sizeof dur);
        snprintf(linha, sizeof linha, i18n("Expira em %s"), dur);
        y += nvLoginLinha(TXT_G18R, linha, 179, 179, 179, cx, y, w, hExpiry)
             + NV_LOGIN_GAP; }
    } else if (qrIndisponivel || st == SES_PEDINDO || qrQuadroErro) {
      // Sem QR valido as linhas manual/codigo/expiry nao renderizam conteudo,
      // mas a coluna flex oficial mantem os tres gaps entre elas e o status
      // (36px): sem isto o cartao de status sobe 36px no carregando/erro.
      y += 3.0f * NV_LOGIN_GAP;
    }
    { float hs = nvLoginStatus(cx, w, y, msg, hStatusLine);
      if (hs > 0.0f) y += hs + NV_LOGIN_GAP; }
  }

  // .qr-terms sits after the content; the actions use margin-top:auto.
  y += 4.0f;
  nvLoginTermos(cx, y, hTerms);
  nvLoginAcoes(cx, yActions, st);

  if (nvLoginServerAberto) nvLoginServidorMenu();
}
#endif

void login_desenhar(Uint32 agora) {
#ifdef NV_TPK_NUVIO_HOME
  if (contaextra_aberto()) { contaextra_desenhar(agora); return; }
  loginNuvioDesenhar(agora);
  if (modo == LG_EMAIL) teclado_desenhar(agora);
  return;
}
#else
  SesEstado st = sessao_estado();
  float y;
  (void)agora;

  { GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
    if (!login_fundo_desenhar(1.0f))
      gfx_cor(tela, 0.0f, NV_COR_FUNDO_R, NV_COR_FUNDO_G, NV_COR_FUNDO_B, 1.0f); }
  // A tela inteira e a camada: nada de tras recebe toque.
  ponteiro_camada();
  ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);

  logoapp_marca((GfxRect){ NV_MARGEM_X, NV_MARGEM_Y, 72.0f, 72.0f }, 1.0f);

  y = 118.0f;
  y += tituloLogin(y);

  if (modo == LG_EMAIL && nuvem_pronta()) {
    desenharEmail(y, agora);
    teclado_desenhar(agora);
    return;
  }

  if (!nuvem_pronta()) {
    // Este caso e de COMPILACAO, nao do usuario: o pacote saiu sem a
    // configuracao do servidor. Dizer "erro ao entrar" mandaria a pessoa tentar
    // de novo para sempre contra algo que nunca vai funcionar.
    linhaCentrada(TXT_HEADLINE, "Este pacote foi montado sem servidor.",
                  236, 108, 108, y, 1.0f);
    linhaCentrada(TXT_BODY,
                  "Quem gerou o .ipk precisa informar a URL e a chave do projeto.",
                  176, 178, 186, y + 62.0f, 1.0f);
    return;
  }

  switch (st) {
    case SES_PEDINDO:
      linhaCentrada(TXT_HEADLINE, "Preparando o código…", 210, 212, 220, y, 1.0f);
      pilula(NV_TELA_W * 0.5f, y + 110.0f, LG_EMAIL_PILL_W, "Entrar com e-mail e senha",
             animFocoQr[0], 1.0f, ptFocoQr, 0);
      break;

    case SES_AGUARDANDO: {
      const char *url = sessao_url_login();
      linhaCentrada(TXT_BODY, "Aponte a câmera do celular para o código:",
                    176, 178, 186, y, 1.0f);
      y += 62.0f;

      gerarTexQr(url);
      if (texQr) {
        // Moldura clara um pouco maior que o simbolo: sobre o fundo escuro da
        // tela, a zona de silencio da textura sozinha ja bastaria, mas a
        // moldura arredondada faz o bloco ler como um cartao e nao como um
        // buraco branco no meio da tela.
        GfxRect moldura = { (NV_TELA_W - LG_QR_LADO - 32.0f) * 0.5f, y - 16.0f,
                            LG_QR_LADO + 32.0f, LG_QR_LADO + 32.0f };
        GfxRect r = { (NV_TELA_W - LG_QR_LADO) * 0.5f, y, LG_QR_LADO, LG_QR_LADO };
        gfx_cor(moldura, 0.06f, 1.0f, 1.0f, 1.0f, 1.0f);
        gfx_tex_aspect_atual = 0.0f;   // 1:1, sem recorte
        gfx_rect(r, texQr, GFX_SNAP, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0, 1.0f);
      } else {
        linhaCentrada(TXT_HEADLINE, "não consegui desenhar o código",
                      236, 108, 108, y + 100.0f, 1.0f);
      }
      y += LG_QR_LADO + 42.0f;

      // O endereco em texto e a saida de emergencia de quem nao tem camera —
      // nao e o caminho principal, e por isso vem em corpo pequeno.
      if (url[0]) linhaCentrada(TXT_CAPTION, url, 150, 152, 160, y, 1.0f);
      y += 46.0f;

      // Sinal de vida. Sem ele a tela fica parada por minutos e parece travada
      // — e a pessoa reinicia o app no meio do login. Respiracao lenta (ciclo
      // de 2s), nao piscada: piscar em texto de espera le como alerta.
      { float a = 0.5f + 0.5f * sinf(pulso * 3.14159f);
        linhaCentrada(TXT_CAPTION, "Aguardando a autorização…",
                      150, 152, 160, y, 0.45f + 0.40f * a); }
      y += 64.0f;
      pilula(NV_TELA_W * 0.5f, y, LG_EMAIL_PILL_W, "Entrar com e-mail e senha",
             animFocoQr[0], 1.0f, ptFocoQr, 0);
      break;
    }

    case SES_TROCANDO:
      linhaCentrada(TXT_HEADLINE, "Autorizado. Entrando…", 210, 212, 220, y, 1.0f);
      break;

    case SES_LOGADO:
      linhaCentrada(TXT_HEADLINE, "Pronto.", 210, 212, 220, y, 1.0f);
      break;

    case SES_ERRO:
    case SES_DESLOGADO:
    default: {
      const char *msg = sessao_erro();
      linhaCentrada(TXT_HEADLINE, msg[0] ? msg : "Não consegui falar com o servidor.",
                    236, 108, 108, y, 1.0f);
      y += 96.0f;
      pilula(NV_TELA_W * 0.5f, y, LG_EMAIL_PILL_W, "Tentar de novo",
             animFocoQr[0], animBotao, ptFocoQr, 0);
      pilula(NV_TELA_W * 0.5f, y + LG_PILL_H + 24.0f, LG_EMAIL_PILL_W, "Entrar com e-mail e senha",
             animFocoQr[1], animBotao, ptFocoQr, 1);
      break;
    }
  }
}

#endif

int login_concluido(void) { return sessao_logada(); }
