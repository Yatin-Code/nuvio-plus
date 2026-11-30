#include "login.h"
#include "iconeapp.h"
#include "logoapp.h"
#include "sessao.h"
#include "nuvem.h"
#include "qrtex.h"
#include "gfx.h"
#include "text.h"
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
// 07.1: the Smart TV route is one QR/email shell.  Keep the old state machine
// and session calls, but give the TV a stable focus model that mirrors the
// official DOM order (server menu, form/action controls, terms, mode, Back).
static int qrTemRetry(void);
enum {
  NV_LOGIN_F_SERVER = 0,
  NV_LOGIN_F_EMAIL,
  NV_LOGIN_F_PASSWORD,
  NV_LOGIN_F_SUBMIT,
  NV_LOGIN_F_TERMS,
  NV_LOGIN_F_MODE,
  NV_LOGIN_F_BACK,
  NV_LOGIN_F_RETRY
};
enum { NV_LOGIN_Z_MAIN = 0, NV_LOGIN_Z_SERVER };

// CSS components-01.css: qr-layout padding/gap, card/input/action metrics.
#define NV_LOGIN_LAYOUT_PAD 48.0f
#define NV_LOGIN_LAYOUT_GAP 36.0f
#define NV_LOGIN_CARD_W 876.0f
#define NV_LOGIN_CARD_H 852.0f
#define NV_LOGIN_INPUT_H 66.0f
#define NV_LOGIN_ACTION_H 78.0f
#define NV_LOGIN_SERVER_D 58.0f

static int nvLoginZona;
static int nvLoginFoco;
static int nvLoginServerFoco;
static int nvLoginServerAberto;

// 07.2: QR status/expiry. sessao.c owns the real 600 s window and the poll
// loop but exposes neither the server expiresAt nor a remaining-time value, so
// this route mirrors that window for the official countdown and switches to
// the expired/retry state the session reports. components-01.css .qr-status:
// 22px, 18px/24px padding, 24px radius; .qr-expiry 18px secondary;
// .qr-login-error 18px #ff8a80.
#define NV_LOGIN_QR_EXPIRA_MS 600000u
#define NV_LOGIN_STATUS_RAIO 24.0f
#define NV_LOGIN_STATUS_PAD_V 18.0f
#define NV_LOGIN_STATUS_PAD_H 24.0f
static Uint32 nvLoginQrInicioMs;
static int nvLoginQrContando;
static int nvLoginQrExpirou;
static int nvLoginQrTinhaRetry;

static int nvLoginN(void) {
  if (modo == LG_EMAIL) return 7;
  return qrTemRetry() ? 4 : 3;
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
      NV_LOGIN_F_MODE, NV_LOGIN_F_BACK };
    return ordem[nvLoginLimita(nvLoginFoco)];
  }
  if (qrTemRetry()) {
    static const int ordem[] = { NV_LOGIN_F_SERVER, NV_LOGIN_F_RETRY,
      NV_LOGIN_F_MODE, NV_LOGIN_F_BACK };
    return ordem[nvLoginLimita(nvLoginFoco)];
  }
  {
    static const int ordem[] = { NV_LOGIN_F_SERVER, NV_LOGIN_F_MODE,
      NV_LOGIN_F_BACK };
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
static void nvLoginQrReiniciar(void) {
  nvLoginQrInicioMs = 0;
  nvLoginQrContando = 0;
  nvLoginQrExpirou = 0;
}
static unsigned nvLoginQrRestante(Uint32 agora) {
  Uint32 passado;
  if (!nvLoginQrContando) return NV_LOGIN_QR_EXPIRA_MS;
  passado = agora - nvLoginQrInicioMs;
  if (passado >= NV_LOGIN_QR_EXPIRA_MS) return 0;
  return NV_LOGIN_QR_EXPIRA_MS - passado;
}
// Official formatDuration: floor to seconds and print mm:ss.
static void nvLoginQrDuracao(unsigned restanteMs, char *dst, size_t tam) {
  unsigned seg = restanteMs / 1000u;
  snprintf(dst, tam, "%02u:%02u", seg / 60u, seg % 60u);
}
// Official strings: auth_qr_generating, auth.qr.waitingApproval,
// auth_qr_finishing, qr_login_success, qr_login_expired and
// auth.qr.serviceUnavailable. The session error is already user-facing.
static const char *nvLoginQrStatus(SesEstado st, int expirou) {
  if (expirou && (st == SES_AGUARDANDO || st == SES_ERRO || st == SES_DESLOGADO))
    return "QR login expired. Generate a new code.";
  switch (st) {
    case SES_PEDINDO: return "Generating QR…";
    case SES_AGUARDANDO: return "Waiting for approval on your phone...";
    case SES_TROCANDO: return "Finishing sign in…";
    case SES_LOGADO: return "Signed in successfully";
    case SES_ERRO:
    case SES_DESLOGADO:
      return sessao_erro()[0] ? sessao_erro()
        : "QR sign-in is temporarily unavailable. Please try again later.";
    default: return "";
  }
}
// sessao.c sets SES_ERRO for both expiry and transport errors; its message is
// the only signal exposed here (it contains "expir" in the shipped locales).
static int nvLoginQrExpirouDe(SesEstado st, const char *erro) {
  return st == SES_ERRO && erro && strstr(erro, "expir") != NULL;
}
// The frame, URL and countdown disappear the moment the local countdown or the
// session reports expiry; the status card and retry row stay visible.
static int nvLoginQrMostraFrame(SesEstado st, int expirou, int temUrl) {
  return !expirou && st == SES_AGUARDANDO && temUrl;
}
// The retry row is inserted at index 1 when the QR fails. Keep the same action
// focused instead of letting the index point at its neighbour.
static void nvLoginQrAjusteFoco(int tinhaRetry, int temRetry) {
  if (tinhaRetry == temRetry) return;
  if (temRetry) {
    if (nvLoginFoco >= 1) nvLoginFoco++;
  } else if (nvLoginFoco > 1) {
    nvLoginFoco--;
  }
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
    snprintf(aviso, sizeof aviso, "%s", "Preencha o e-mail e a senha.");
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
  nvLoginFocarTipo(qrTemRetry() ? NV_LOGIN_F_RETRY : NV_LOGIN_F_MODE);
  nvLoginQrTinhaRetry = qrTemRetry();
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

void login_evento(const SDL_Event *e) {
#ifdef NV_TPK_NUVIO_HOME
  SDL_Keycode k;
  int ok, voltar;
  if (teclado_aberto()) { teclado_evento(e); return; }
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  ok = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && !e->key.repeat;
  voltar = k == SDLK_AC_BACK || k == SDLK_ESCAPE || e->key.keysym.scancode == NV_SCANCODE_BACK;

  // The server menu is deliberately limited to the auth-mode switch in this
  // checkpoint; server settings/profiles remain owned by their existing routes.
  if (nvLoginServerAberto) {
    if (voltar) { nvLoginServerAberto = 0; nvLoginZona = NV_LOGIN_Z_MAIN; nvLoginFocarTipo(NV_LOGIN_F_SERVER); return; }
    if (k == SDLK_UP) nvLoginServerFoco = 0;
    else if (k == SDLK_DOWN) nvLoginServerFoco = 0;
    else if (ok && nvLoginServerFoco == 0) {
      nvLoginServerAberto = 0;
      nvLoginZona = NV_LOGIN_Z_MAIN;
      if (modo == LG_EMAIL) {
        nvLoginVoltarQr();
        nvLoginFocarTipo(NV_LOGIN_F_MODE);
      } else if (nuvem_pronta()) {
        abrirEmail();
        nvLoginFocarTipo(NV_LOGIN_F_EMAIL);
      } else {
        nvLoginFocarTipo(NV_LOGIN_F_SERVER);
      }
    }
    return;
  }

  if (voltar) {
    // Native login is an app gate, so Back returns from email to the unified
    // QR surface. The visible Back action follows the same safe local route.
    if (modo == LG_EMAIL) { nvLoginVoltarQr(); nvLoginFocarTipo(NV_LOGIN_F_MODE); }
    return;
  }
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
    case NV_LOGIN_F_RETRY:
      nvLoginQrReiniciar();
      if (sessao_estado() == SES_ERRO || sessao_estado() == SES_DESLOGADO)
        sessao_login_comecar();
      return;
    case NV_LOGIN_F_MODE:
      if (modo == LG_EMAIL) {
        nvLoginVoltarQr();
        nvLoginFocarTipo(NV_LOGIN_F_MODE);
      } else if (nuvem_pronta()) {
        abrirEmail();
        nvLoginFocarTipo(NV_LOGIN_F_EMAIL);
      }
      return;
    case NV_LOGIN_F_BACK:
      if (modo == LG_EMAIL) { nvLoginVoltarQr(); nvLoginFocarTipo(NV_LOGIN_F_MODE); }
      return;
    case NV_LOGIN_F_TERMS:
    default:
      return; // Terms is an official focusable link; no browser route on TV yet.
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
      if (!nvLoginQrContando) { nvLoginQrContando = 1; nvLoginQrInicioMs = agora; }
      if (nvLoginQrRestante(agora) == 0) nvLoginQrExpirou = 1;
    } else if (st == SES_PEDINDO || st == SES_TROCANDO || st == SES_LOGADO) {
      nvLoginQrReiniciar();
    }
    if (modo == LG_QR) {
      int temRetry = qrTemRetry();
      nvLoginQrAjusteFoco(nvLoginQrTinhaRetry, temRetry);
      nvLoginQrTinhaRetry = temRetry;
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
static void nvLoginFocoRect(GfxRect r, int focado) {
  float ar, ag, ab;
  if (!focado) return;
  ajustes_acento(&ar, &ag, &ab);
  gfx_vidro_aro((GfxRect){ r.x - 6.0f, r.y - 6.0f, r.w + 12.0f, r.h + 12.0f },
                NV_RAIO_CARD, 2.5f, ar, ag, ab, 0.95f);
}
static void nvLoginBotao(float x, float y, float w, const char *rot, int focado) {
  GfxRect r = { x, y, w, NV_LOGIN_ACTION_H };
  TxtLinha t;
  gfx_cor(r, NV_RAIO_PILL, 1.0f, 1.0f, 1.0f, focado ? 0.92f : 0.12f);
  nvLoginFocoRect(r, focado);
  t = txt_linha_corta(TXT_BODY, rot, focado ? 24 : 220, focado ? 24 : 220,
                      focado ? 24 : 220, 255, w - 48.0f);
  txt_desenhar_alpha(t, x + (w - t.w) * 0.5f, y + (NV_LOGIN_ACTION_H - t.h) * 0.5f, 1.0f);
}
static void nvLoginCampo(float x, float y, float w, int tipo, const char *rot,
                         const char *valor, int oculto) {
  GfxRect r = { x, y + 26.0f, w, NV_LOGIN_INPUT_H };
  TxtLinha label = txt_linha(TXT_CAPTION, rot, 176, 178, 186, 255);
  txt_desenhar_alpha(label, x + 4.0f, y, 1.0f);
  gfx_cor(r, NV_RAIO_CARD, 1.0f, 1.0f, 1.0f, nvLoginFocado(tipo) ? 0.13f : 0.07f);
  nvLoginFocoRect(r, nvLoginFocado(tipo));
  if (valor && valor[0]) {
    char pontos[TECLADO_LONGO * 3 + 1];
    const char *texto = valor;
    TxtLinha t;
    if (oculto) {
      size_t i, n = strlen(valor);
      for (i = 0; i < n && i < TECLADO_LONGO; i++) memcpy(pontos + i * 3, "\xE2\x80\xA2", 3);
      pontos[i * 3] = 0; texto = pontos;
    }
    t = txt_linha_corta(TXT_HEADLINE, texto, 240, 242, 248, 255, w - 40.0f);
    txt_desenhar_alpha(t, x + 20.0f, r.y + (r.h - t.h) * 0.5f, 1.0f);
  }
}
static void nvLoginStatus(float cx, float w, float y, const char *texto) {
  TxtLinha t;
  GfxRect r;
  if (!texto || !texto[0]) return;
  t = txt_linha_corta(TXT_CAPTION, texto, 176, 178, 186, 255,
                      w - 2.0f * NV_LOGIN_STATUS_PAD_H);
  r = (GfxRect){ cx - w * 0.5f, y, w, t.h + 2.0f * NV_LOGIN_STATUS_PAD_V };
  // .qr-status: 100% width, 1px rgb(51 51 51 / .35) border, centred copy.
  gfx_cor((GfxRect){ r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f },
          NV_LOGIN_STATUS_RAIO + 1.0f, 0.20f, 0.20f, 0.20f, 1.0f);
  gfx_cor(r, NV_LOGIN_STATUS_RAIO, 0.067f, 0.067f, 0.067f, 1.0f);
  txt_desenhar_alpha(t, cx - t.w * 0.5f,
                     r.y + NV_LOGIN_STATUS_PAD_V, 1.0f);
}
static void loginNuvioDesenhar(Uint32 agora) {
  SesEstado st = sessao_estado();
  float cardX = nvLoginCardX(), cardW = nvLoginCardW();
  float cardH = NV_LOGIN_CARD_H, cardY;
  float leftW = cardX - NV_LOGIN_LAYOUT_PAD - NV_LOGIN_LAYOUT_GAP;
  float cx = cardX + cardW * 0.5f;
  if (cardH > NV_TELA_H - 72.0f) cardH = NV_TELA_H - 72.0f;
  cardY = (NV_TELA_H - cardH) * 0.5f;

  { GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
    if (!login_fundo_desenhar(1.0f))
      gfx_cor(tela, 0.0f, NV_COR_FUNDO_R, NV_COR_FUNDO_G, NV_COR_FUNDO_B, 1.0f); }
  ponteiro_camada();
  ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);

  // Official qr-layout: server trigger at 48/28, left copy, right card.
  { GfxRect b = { NV_LOGIN_LAYOUT_PAD, 28.0f, NV_LOGIN_SERVER_D, NV_LOGIN_SERVER_D };
    gfx_cor(b, NV_RAIO_PILL, 1.0f, 1.0f, 1.0f,
            nvLoginFocado(NV_LOGIN_F_SERVER) ? 0.92f : 0.12f);
    nvLoginFocoRect(b, nvLoginFocado(NV_LOGIN_F_SERVER));
    { TxtLinha t = txt_linha(TXT_HEADLINE, "...", 220, 220, 220, 255);
      txt_desenhar_alpha(t, b.x + (b.w - t.w) * 0.5f, b.y + (b.h - t.h) * 0.5f, 1.0f); } }
  logoapp_marca((GfxRect){ NV_LOGIN_LAYOUT_PAD, NV_LOGIN_LAYOUT_PAD + 86.0f, 72.0f, 72.0f }, 1.0f);
  { float y = NV_TELA_H * 0.36f;
    TxtLinha t = txt_linha_corta(TXT_TITULO1, "Entrar na sua conta", 255, 255, 255, 255, leftW);
    txt_desenhar_alpha(t, NV_LOGIN_LAYOUT_PAD + (leftW - t.w) * 0.5f, y, 1.0f);
    t = txt_linha_corta(TXT_BODY,
      modo == LG_EMAIL ? "Use o e-mail e a senha da sua conta Nuvio."
                        : "Aponte a câmera do celular para entrar.",
      176, 178, 186, 255, leftW);
    txt_desenhar_alpha(t, NV_LOGIN_LAYOUT_PAD + (leftW - t.w) * 0.5f, y + 76.0f, 1.0f); }

  // Card metrics follow components-01.css: 876x852 cap, 34px side padding.
  gfx_cor((GfxRect){ cardX, cardY, cardW, cardH }, NV_RAIO_CARD, 0.067f, 0.067f, 0.067f, 1.0f);
  { TxtLinha t = txt_linha_corta(TXT_TITULO2, "Conta Nuvio", 255, 255, 255, 255, cardW - 68.0f);
    txt_desenhar_alpha(t, cx - t.w * 0.5f, cardY + 44.0f, 1.0f); }
  { TxtLinha t = txt_linha_corta(TXT_BODY,
      modo == LG_EMAIL ? "Enter your email and password to continue."
                        : "Scan the QR code or enter the short code in your browser.",
      176, 178, 186, 255, cardW - 68.0f);
    txt_desenhar_alpha(t, cx - t.w * 0.5f, cardY + 104.0f, 1.0f); }

  if (modo == LG_EMAIL) {
    float x = cardX + 34.0f, w = cardW - 68.0f, y = cardY + 156.0f;
    nvLoginCampo(x, y, w, NV_LOGIN_F_EMAIL, "E-mail", email, 0);
    y += 112.0f;
    nvLoginCampo(x, y, w, NV_LOGIN_F_PASSWORD, "Senha", senha, !senhaVisivel);
    y += 112.0f;
    nvLoginBotao(x, y, w, st == SES_EMAIL ? "Entrando…" : "Entrar", nvLoginFocado(NV_LOGIN_F_SUBMIT));
    y += NV_LOGIN_ACTION_H + 22.0f;
    { TxtLinha t = txt_linha_corta(TXT_CAPTION, "Ao entrar, você concorda com os Termos.",
                                    nvLoginFocado(NV_LOGIN_F_TERMS) ? 245 : 150,
                                    nvLoginFocado(NV_LOGIN_F_TERMS) ? 245 : 150,
                                    nvLoginFocado(NV_LOGIN_F_TERMS) ? 245 : 150, 255, w);
      txt_desenhar_alpha(t, cx - t.w * 0.5f, y, 1.0f); }
    y += 48.0f;
    if (aviso[0] || (st != SES_EMAIL && sessao_erro_email()[0])) {
      const char *msg = aviso[0] ? aviso : sessao_erro_email();
      // .qr-login-error: 18px #ff8a80.
      TxtLinha t = txt_linha_corta(TXT_CAPTION2, msg, 255, 138, 128, 255, w);
      txt_desenhar_alpha(t, cx - t.w * 0.5f, y, 1.0f); y += t.h + 18.0f;
    }
    nvLoginBotao(x, cardY + cardH - 2.0f * NV_LOGIN_ACTION_H - 34.0f,
                 w, "Usar o código QR", nvLoginFocado(NV_LOGIN_F_MODE));
    nvLoginBotao(x, cardY + cardH - NV_LOGIN_ACTION_H - 24.0f,
                 w, "Voltar", nvLoginFocado(NV_LOGIN_F_BACK));
  } else {
    float y = cardY + 156.0f;
    int expirou = nvLoginQrExpirou || nvLoginQrExpirouDe(st, sessao_erro());
    if (nvLoginQrMostraFrame(st, expirou, sessao_url_login()[0] != 0)) {
      gerarTexQr(sessao_url_login());
      if (texQr) {
        // .qr-code-frame: 360x360 box, 18px padding, 18px radius; the symbol
        // itself is the 324x324 content box.
        GfxRect frame = { cx - 180.0f, y, 360.0f, 360.0f };
        GfxRect r = { frame.x + 18.0f, frame.y + 18.0f, 324.0f, 324.0f };
        gfx_cor(frame, 18.0f, 1.0f, 1.0f, 1.0f, 1.0f);
        gfx_tex_aspect_atual = 0.0f;
        gfx_rect(r, texQr, GFX_SNAP, 0, 0, 0, 0, 0, 0, 0, 1.0f);
      }
      y += 366.0f;
      { TxtLinha t = txt_linha_corta(TXT_CAPTION2, sessao_url_login(), 150, 152, 160, 255, cardW - 68.0f);
        txt_desenhar_alpha(t, cx - t.w * 0.5f, y, 1.0f); }
      y += 26.0f;
      { char dur[16], linha[48];
        nvLoginQrDuracao(nvLoginQrRestante(agora), dur, sizeof dur);
        snprintf(linha, sizeof linha, "Expires in %s", dur);
        TxtLinha t = txt_linha(TXT_CAPTION2, linha, 176, 178, 186, 255);
        txt_desenhar_alpha(t, cx - t.w * 0.5f, y, 1.0f); }
      y += 30.0f;
      nvLoginStatus(cx, cardW - 68.0f, y, nvLoginQrStatus(st, expirou));
    } else {
      const char *msg = !nuvem_pronta() ? "Este pacote foi montado sem servidor."
                                        : nvLoginQrStatus(st, expirou);
      nvLoginStatus(cx, cardW - 68.0f, y + 96.0f, msg);
    }
    if (qrTemRetry())
      nvLoginBotao(cardX + 34.0f, cardY + cardH - 3.0f * NV_LOGIN_ACTION_H - 56.0f,
                   cardW - 68.0f, "Tentar de novo", nvLoginFocado(NV_LOGIN_F_RETRY));
    nvLoginBotao(cardX + 34.0f, cardY + cardH - 2.0f * NV_LOGIN_ACTION_H - 42.0f,
                 cardW - 68.0f, "Entrar com e-mail e senha", nvLoginFocado(NV_LOGIN_F_MODE));
    nvLoginBotao(cardX + 34.0f, cardY + cardH - NV_LOGIN_ACTION_H - 24.0f,
                 cardW - 68.0f, "Voltar", nvLoginFocado(NV_LOGIN_F_BACK));
  }

  if (nvLoginServerAberto) {
    GfxRect menu = { NV_LOGIN_LAYOUT_PAD, 96.0f, 380.0f, 112.0f };
    gfx_cor(menu, NV_RAIO_CARD, 0.10f, 0.10f, 0.10f, 1.0f);
    { TxtLinha t = txt_linha(TXT_CAPTION, "Opções do servidor", 176, 178, 186, 255);
      txt_desenhar_alpha(t, menu.x + 18.0f, menu.y + 14.0f, 1.0f); }
    nvLoginBotao(menu.x + 14.0f, menu.y + 42.0f, menu.w - 28.0f,
                 modo == LG_EMAIL ? "Usar o código QR" : "Entrar com e-mail",
                 nvLoginZona == NV_LOGIN_Z_SERVER && nvLoginServerFoco == 0);
  }
}
#endif

void login_desenhar(Uint32 agora) {
#ifdef NV_TPK_NUVIO_HOME
  loginNuvioDesenhar(agora);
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
