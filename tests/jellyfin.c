// F11 Jellyfin: protocol + integration against tests/jellyfin_server.py.
// No external provider, no real server, never prints tokens or passwords.
#include "jellyfin.h"
#include "idbase.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

// ---- stubs for the app modules jellyfin.c talks to (no dados.c/perfis.c)
static char dirDados[512];
static int perfilAtivo = 1;
int perfis_ativo(void) { return perfilAtivo; }
char *dados_caminho(char *dst, unsigned tam, const char *nome) {
  snprintf(dst, tam, "%s/%s", dirDados, nome);
  return dst;
}
char *dados_ler(const char *nome) {
  char c[700];
  FILE *f;
  long n;
  char *b;
  dados_caminho(c, sizeof c, nome);
  f = fopen(c, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
  b = malloc((size_t)n + 1);
  n = (long)fread(b, 1, (size_t)n, f);
  fclose(f);
  b[n] = 0;
  return b;
}
int dados_apagar(const char *nome) { char c[700]; dados_caminho(c, sizeof c, nome); return remove(c) == 0; }
void dados_fs_travar(void) {}
void dados_fs_liberar(void) {}

static char base[256], raiz[256];

static unsigned long long ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (unsigned long long)t.tv_sec * 1000ull + (unsigned long long)t.tv_nsec / 1000000ull;
}
static void dormir(unsigned m) { struct timespec d = { m / 1000, (long)(m % 1000) * 1000000L }; nanosleep(&d, NULL); }

static char *controle(const char *rota) {
  char url[400];
  RedePedido p;
  RedeResposta r;
  char *c;
  snprintf(url, sizeof url, "%s/control/%s", raiz, rota);
  memset(&p, 0, sizeof p);
  p.url = url;
  rede_pedir(&p, &r);
  assert(r.erro == REDE_OK && r.status == 200);
  c = strdup(r.corpo ? r.corpo : "");
  rede_resposta_limpar(&r);
  return c;
}
static int conta(const char *h, const char *agulha) {
  int n = 0;
  for (; (h = strstr(h, agulha)) != NULL; h += strlen(agulha)) n++;
  return n;
}

static JfEstado esperarEstado(JfEstado alvo, unsigned prazo) {
  unsigned long long fim = ms() + prazo;
  JfEstado e;
  char d[160];
  while ((e = jellyfin_estado(d, sizeof d)) != alvo && ms() < fim) dormir(20);
  return e;
}

static void testarIds(void) {
  char id[JFID_MAX], tag[JFID_TAG + 1], item[JFID_ITEM + 1];
  assert(jfid_montar(id, sizeof id, "0F1E2D3C-4B5A-6978-8796-A5B4C3D2E1F0", "C0FFEE000000000000000000000000AB"));
  assert(!strcmp(id, "jf:0f1e2d3c.c0ffee000000000000000000000000ab"));
  assert(strlen(id) < 64);
  assert(jfid_e(id) && !jfid_e("tt0111161") && !jfid_e("kitsu:1"));
  // Whole id is the base: no invented season/episode, no collision with tt.
  assert(idbase_len(id) == strlen(id));
  assert(!idbase_tem_episodio(id));
  assert(jfid_partes(id, tag, item) && !strcmp(tag, "0f1e2d3c"));
  assert(!jfid_partes("jf:0f1e2d3c.abc:1:2", tag, item));
  assert(!jfid_partes("jf:zzzz2d3c.abc", tag, item));
  assert(!jfid_montar(id, sizeof id, "short", "abc"));
  assert(!jfid_montar(id, sizeof id, "0f1e2d3c4b5a69788796a5b4c3d2e1f0", "../etc"));
  printf("ids ok\n");
}

static void testarUrl(void) {
  char u[512];
  assert(jf_url_normalizar("192.168.1.5:8096", u, sizeof u) == JF_OK && !strcmp(u, "http://192.168.1.5:8096"));
  assert(jf_url_normalizar(" HTTPS://media.example/jellyfin/ ", u, sizeof u) == JF_OK &&
         !strcmp(u, "https://media.example/jellyfin"));
  assert(jf_url_normalizar("http://user:pw@host", u, sizeof u) == JF_ERR_ENTRADA);
  assert(jf_url_normalizar("ftp://host", u, sizeof u) == JF_ERR_ENTRADA);
  assert(jf_url_normalizar("http://host/?x=1", u, sizeof u) == JF_ERR_ENTRADA);
  assert(jf_url_normalizar("ho st", u, sizeof u) == JF_ERR_ENTRADA);
  assert(jf_url_normalizar("", u, sizeof u) == JF_ERR_ENTRADA);
  printf("url ok\n");
}

static void testarProtocolo(void) {
  JfConta c;
  char segredo[160], codigo[16], senha[64], perfil[2048];
  JfBiblioteca libs[JF_FIL_MAX];
  CatItem *itens = calloc(100, sizeof *itens), det;
  CatEp eps[16];
  JfPlayback *pb = malloc(sizeof *pb);
  int n, total, e, k;
  char *ev;
  memset(&c, 0, sizeof c);
  snprintf(c.dispositivoId, sizeof c.dispositivoId, "nuvio-test-p1");
  // Without the reverse-proxy prefix the route is not a Jellyfin root.
  assert(jf_publico(raiz, NULL, &c) == JF_ERR_FORMATO);
  assert(jf_publico(base, NULL, &c) == JF_OK);
  assert(!strcmp(c.base, base) && !strcmp(c.servidorNome, "Home Server") && !strcmp(c.versao, "10.10.3"));
  assert(!strcmp(c.servidorId, "0f1e2d3c4b5a69788796a5b4c3d2e1f0"));
  // Quick Connect: Initiate is POST; pending, then approved.
  assert(jf_qc_habilitado(&c, NULL) == 1);
  assert(jf_qc_iniciar(&c, NULL, segredo, sizeof segredo, codigo, sizeof codigo) == JF_OK);
  assert(!strcmp(codigo, "482913"));
  assert(jf_qc_conferir(&c, NULL, "nope") == JF_ERR_EXPIRADO);
  assert(jf_qc_conferir(&c, NULL, segredo) == 0);
  assert(jf_qc_conferir(&c, NULL, segredo) == 1);
  assert(jf_qc_autenticar(&c, NULL, segredo) == JF_OK && c.token[0] && !strcmp(c.usuarioNome, "ana"));
  // Password: wrong is 401, right gives a token; the buffer is wiped both ways.
  snprintf(senha, sizeof senha, "wrong");
  assert(jf_autenticar_senha(&c, NULL, "ana", senha) == JF_ERR_AUTH);
  assert(senha[0] == 0);
  snprintf(senha, sizeof senha, "%s", "p\xc3\xa4ssw\xc3\xb6rd \"quoted\"");
  assert(jf_autenticar_senha(&c, NULL, "ana", senha) == JF_OK);
  assert(senha[0] == 0);
  assert(!strcmp(c.usuarioId, "aa11bb22cc33dd44ee55ff6677889900"));
  // Libraries: music and playlists filtered out; every catalog view of a
  // many-library server is listed (was capped at 6 and movies/tvshows only, #468).
  n = jf_bibliotecas(&c, NULL, libs, JF_FIL_MAX);
  assert(n == 11 && !strcmp(libs[0].tipo, "movie") && !strcmp(libs[1].tipo, "series"));
  assert(!strcmp(libs[10].nome, "Catalog 8") && !strcmp(libs[4].tipo, "movie"));
  assert(jf_por_fileira(n) == JF_ITENS_MAX / 11 && jf_por_fileira(2) == JF_POR_FILEIRA);
  // Paging: 60 movies, two pages, prefixed ids, root-level fields.
  n = jf_itens(&c, NULL, libs[0].id, 0, 24, itens, 100, &total);
  assert(n == 24 && total == 60);
  assert(jfid_e(itens[0].imdb) && !strcmp(itens[0].tipo, "movie") && !strcmp(itens[0].titulo, "Movie 00"));
  assert(itens[0].progresso == 50 && itens[0].restanteMin == 60 && strstr(itens[0].genero, "Mystery"));
  assert(strstr(itens[0].poster, "/jf/Items/") && !strstr(itens[0].poster, "api_key") && !strstr(itens[0].poster, c.token));
  n = jf_itens(&c, NULL, libs[0].id, 48, 24, itens, 100, &total);
  assert(n == 12 && !strcmp(itens[0].titulo, "Movie 48"));
  n = jf_itens(&c, NULL, libs[1].id, 0, 24, itens, 100, &total);
  assert(n == 1 && !strcmp(itens[0].tipo, "series"));   // episode row ignored
  // Detail: nested MediaSources "Name"/"RunTimeTicks" must not win.
  e = jf_detalhe(&c, NULL, "00000000000000000000000c0ffee001", &det);
  assert(e == JF_OK && !strcmp(det.titulo, "Movie 01") && det.nElenco == 2 && !strcmp(det.direcao, "Dir Ector"));
  assert(strstr(det.meta, "120 min"));
  n = jf_episodios(&c, NULL, "abcdef0123456789abcdef0123456789", eps, 16);
  assert(n == 6 && eps[3].temporada == 2 && eps[3].episodio == 1 && jfid_e(eps[3].vid));
  assert(!strcmp(eps[0].data, "11/01/2019"));
  // Device profiles per backend.
  for (k = JF_BACKEND_HOST; k <= JF_BACKEND_TPK; k++) {
    assert(jf_perfil_dispositivo((JfBackend)k, perfil, sizeof perfil));
    assert(strstr(perfil, "DirectPlayProfiles") && !strstr(perfil, "dts"));
  }
  assert(!jf_perfil_dispositivo(JF_BACKEND_WGT, perfil, sizeof perfil));
  // PlaybackInfo: direct play first, transcode HLS from the server's URL.
  e = jf_playbackinfo(&c, NULL, "00000000000000000000000c0ffee001", JF_BACKEND_ANDROID, pb);
  assert(e == JF_OK && pb->n == 2);
  assert(pb->sessao[0].metodo == JF_METODO_DIRETO && pb->fonte[0].altura == 2160);
  assert(strstr(pb->fonte[0].url, "/jf/Videos/") && strstr(pb->fonte[0].url, "static=true") &&
         strstr(pb->fonte[0].url, "api_key="));
  assert(!strstr(pb->fonte[0].descricao, "/srv/private"));
  assert(strstr(pb->fonte[0].descricao, "HDR10") && strstr(pb->fonte[0].descricao, "EAC3 5.1"));
  assert(pb->sessao[1].metodo == JF_METODO_TRANSCODE && strstr(pb->fonte[1].url, "/jf/videos/") &&
         strstr(pb->fonte[1].url, "master.m3u8") && strstr(pb->fonte[1].url, "api_key="));
  assert(!strcmp(pb->sessao[0].sessaoId, "ps0001") && !strcmp(pb->fonte[0].provedor, "Jellyfin"));
  // Check-ins carry int64 ticks: 3 h = 108,000,000,000 ticks.
  free(controle("reset"));
  assert(jf_reportar(&c, NULL, JF_REL_INICIO, &pb->sessao[1], 0) == JF_OK);
  assert(jf_reportar(&c, NULL, JF_REL_PROGRESSO, &pb->sessao[1], 10800.0) == JF_OK);
  assert(jf_reportar(&c, NULL, JF_REL_FIM, &pb->sessao[1], 10800.0) == JF_OK);
  ev = controle("events");
  assert(conta(ev, "\"Playing\"") == 1 && conta(ev, "\"Progress\"") == 1 && conta(ev, "\"Stopped\"") == 1);
  assert(strstr(ev, "108000000000") && strstr(ev, "\"Transcode\"") && strstr(ev, "\"release\""));
  free(ev);
  assert(jf_ticks(1.5) == 15000000LL && jf_seg(15000000LL) == 1.5);
  // 401 after the server revokes the token.
  free(controle("revoke"));
  assert(jf_bibliotecas(&c, NULL, libs, 6) == JF_ERR_AUTH);
  free(itens); free(pb);
  printf("protocol ok\n");
}

static void testarIntegracao(void) {
  char nome[700], *arq, senha[64];
  struct stat st;
  CatItem *itens = calloc(JF_FIL_MAX * JF_POR_FILEIRA, sizeof *itens);
  CatFileira fils[JF_FIL_MAX];
  CatItem det;
  CatEp eps[16];
  Stream *lista;
  unsigned v0;
#ifdef NV_TPK_NUVIO_HOME
  unsigned v1;
#endif
  int n, ni, r;
  unsigned long long t0, fim;
  char alvo[64], *ev;

  jellyfin_carregar();
  assert(jellyfin_estado(NULL, 0) == JF_EST_SEM_SERVIDOR);
  assert(!jellyfin_definir_servidor("http://u:p@bad"));
  assert(jellyfin_definir_servidor(base));
  assert(esperarEstado(JF_EST_SERVIDOR_OK, 5000) == JF_EST_SERVIDOR_OK);
  assert(jellyfin_qc_permitido() == 1);
  assert(!strncmp(jellyfin_servidor_curto(), "127.0.0.1:", 10));
  v0 = jellyfin_fileiras_versao();
  snprintf(senha, sizeof senha, "%s", "p\xc3\xa4ssw\xc3\xb6rd \"quoted\"");
  assert(jellyfin_entrar_senha("ana", senha));
  assert(senha[0] == 0);
  assert(esperarEstado(JF_EST_CONECTADO, 5000) == JF_EST_CONECTADO);
  // Token file: 0600, has the token, never the password.
  dados_caminho(nome, sizeof nome, "jellyfin-p1.txt");
  assert(stat(nome, &st) == 0 && (st.st_mode & 077) == 0);
  arq = dados_ler("jellyfin-p1.txt");
  assert(arq && strstr(arq, "token=pwtoken") && !strstr(arq, "ssw") && strstr(arq, "dev=nuvio-"));
  free(arq);
  // Home rows arrive as a new snapshot version.
  fim = ms() + 5000;
  while (jellyfin_fileiras_versao() == v0 && ms() < fim) dormir(20);
  n = jellyfin_fileiras_copiar(itens, JF_ITENS_MAX, fils, JF_FIL_MAX, &ni);
  assert(n == 2 && ni == jf_por_fileira(11) + 1);
  assert(jellyfin_chave_fileira(fils[0].chave) && !fils[0].base[0] && strstr(fils[0].titulo, "Jellyfin"));
#ifdef NV_TPK_NUVIO_HOME
  {
    JfBiblioteca libs[JF_FIL_MAX];
    char server[40], name[96];
    int count = jf_bibliotecas_copiar(JF_TIPO_JELLYFIN, libs, JF_FIL_MAX, server, name);
    assert(count == 11 && !strcmp(name, "Home Server") && !strcmp(libs[2].nome, "Catalog 0"));
    CatItem page[2];
    int total = 0;
    assert(jf_biblioteca_pagina(JF_TIPO_JELLYFIN, itens[0].imdb,
                               fils[0].chave + sizeof "jellyfin_" - 1, 48, page, 2, &total) == 2);
    assert(total > 50 && strcmp(page[0].imdb, itens[0].imdb));
    assert(jf_biblioteca_pagina(JF_TIPO_JELLYFIN, itens[0].imdb, libs[2].id,
                               0, page, 2, &total) == 0 && total == 0);
    assert(jf_biblioteca_pagina(JF_TIPO_JELLYFIN, "jf:deadbeef.c0ffee001",
                               fils[0].chave + sizeof "jellyfin_" - 1, 0, page, 2, &total) < 0);
  }
#endif
  // Title page through the profile's connection.
  det = itens[jf_por_fileira(11)];                 // the series
  r = jellyfin_ficha(&det, eps, 16);
  assert(r == 6 && det.nTemporadas == 2 && det.temporadas[1] == 2);
  // Sources: request, poll, ready.
  snprintf(alvo, sizeof alvo, "%s", itens[1].imdb);
  free(controle("reset"));
  assert(jellyfin_fontes_pedir(alvo));
  fim = ms() + 5000;
  while ((r = jellyfin_fontes_colher(alvo, &lista, &n)) == JF_FONTES_PENDENTE && ms() < fim) dormir(20);
  assert(r == JF_FONTES_PRONTO && n == 2 && lista);
  // A source from another server is refused before any request.
  assert(!jellyfin_fontes_pedir("jf:deadbeef.c0ffee001"));
  // Check-ins: nothing before real playback; start; pause; progress cadence; stop.
  jellyfin_reproducao_tick(lista[0].url, 0, 7200, 0);
  jellyfin_reproducao_tick("https://addon.example/x.mp4", 1, 7200, 1);   // unknown URL ignored
  jellyfin_reproducao_tick(lista[0].url, 1, 7200, 1);
  jellyfin_reproducao_tick(lista[0].url, 2, 7200, 1);                    // < 10 s: no progress
  jellyfin_reproducao_tick(lista[0].url, 3, 7200, 0);                    // pause, immediate
  jellyfin_reproducao_tick(lista[1].url, 0, 7200, 1);                    // source switch: stop 0, start 1
  jellyfin_reproducao_fim(lista[0].url, 3, 7200);                        // already stopped
  jellyfin_reproducao_fim(lista[1].url, 5, 7200);                        // stop + transcode release
  jellyfin_reproducao_tick(lista[0].url, 4, 7200, 1);                    // session gone
  fim = ms() + 5000;
  while (jellyfin_relatorios_pendentes() && ms() < fim) dormir(20);
  ev = controle("events");
  assert(conta(ev, "\"Playing\"") == 2 && conta(ev, "\"Progress\"") == 1 && conta(ev, "\"Stopped\"") == 2);
  assert(strstr(ev, "\"pause\"") && strstr(ev, "\"DirectPlay\"") && conta(ev, "\"release\"") == 1);
  // Order: start(0), pause(0), stop(0) at its last position, start(1), stop(1).
  { const char *a = strstr(ev, "\"Stopped\", \"ticks\": 30000000"), *b = strstr(ev, "\"Transcode\"");
    assert(a && b && a < b); }
  assert(strstr(ev, jellyfin_backend_nome(jellyfin_backend())));
  free(ev);
  free(lista);

#ifdef NV_TPK_NUVIO_HOME
  // PER-PROVIDER ENABLED: turning this provider off hides its Home rows, title
  // metadata and sources, and refreshes Home, while the account stays connected
  // and manageable. The choice is persisted next to the profile's account and
  // an older record without the line stays enabled.
  assert(jellyfin_media_ativo());
  v1 = jellyfin_fileiras_versao();
  assert(jellyfin_media_definir_ativo(0));
  assert(!jellyfin_media_ativo() && jellyfin_conectado());
  assert(jellyfin_fileiras_versao() != v1);
  assert(jellyfin_fileiras_copiar(itens, JF_ITENS_MAX, fils, JF_FIL_MAX, &ni) == 0 && ni == 0);
  det = itens[1];
  assert(jellyfin_ficha(&det, eps, 16) == -1);
  assert(!jellyfin_fontes_pedir(alvo));
  assert(jellyfin_fontes_colher(alvo, &lista, &n) == JF_FONTES_FALHOU && !lista);
  arq = dados_ler("jellyfin-p1.txt");
  assert(arq && strstr(arq, "ativo=0"));
  free(arq);

  // Reload is the normal relaunch path: disabled survives, account survives.
  jellyfin_carregar();
  assert(!jellyfin_media_ativo() && jellyfin_conectado());
  assert(jellyfin_fileiras_copiar(itens, JF_ITENS_MAX, fils, JF_FIL_MAX, &ni) == 0 && ni == 0);

  // Enabling refreshes the snapshot again and drops the disabled marker.
  v1 = jellyfin_fileiras_versao();
  assert(jellyfin_media_definir_ativo(1));
  assert(jellyfin_media_ativo() && jellyfin_conectado());
  assert(jellyfin_fileiras_versao() != v1);
  arq = dados_ler("jellyfin-p1.txt");
  assert(arq && !strstr(arq, "ativo=0"));
  free(arq);
  fim = ms() + 5000;
  while (jellyfin_fileiras_copiar(itens, JF_ITENS_MAX, fils, JF_FIL_MAX, &ni) != 2 &&
         ms() < fim)
    dormir(20);
  assert(ni == jf_por_fileira(11) + 1);

  // A disable while sources are in flight fences the late answer too.
  free(controle("slow?s=1"));
  assert(jellyfin_fontes_pedir(alvo));
  dormir(100);
  assert(jellyfin_media_definir_ativo(0));
  assert(jellyfin_fontes_colher(alvo, &lista, &n) == JF_FONTES_FALHOU && !lista);
  dormir(1200);
  assert(jellyfin_fontes_colher(alvo, &lista, &n) == JF_FONTES_FALHOU && !lista);
  assert(jellyfin_media_definir_ativo(1));
  fim = ms() + 5000;
  while (jellyfin_fileiras_copiar(itens, JF_ITENS_MAX, fils, JF_FIL_MAX, &ni) != 2 &&
         ms() < fim)
    dormir(20);
  assert(ni == jf_por_fileira(11) + 1);
#endif

  // CANCELLATION ON PROFILE SWITCH: a hung PlaybackInfo (server sleeps 4 s)
  // must be cut, its late answer dropped, and the new profile isolated.
  free(controle("slow?s=4"));
  assert(jellyfin_fontes_pedir(alvo));
  dormir(300);
  t0 = ms();
  perfilAtivo = 2;
  jellyfin_perfil_trocou();
  assert(jellyfin_estado(NULL, 0) == JF_EST_SEM_SERVIDOR);
  assert(jellyfin_fontes_colher(alvo, &lista, &n) == JF_FONTES_FALHOU && !lista);
  assert(jellyfin_fileiras_copiar(itens, JF_FIL_MAX * JF_POR_FILEIRA, fils, JF_FIL_MAX, &ni) == 0);
  // The control worker is free again well before the 4 s answer.
  assert(jellyfin_definir_servidor(base));
  assert(esperarEstado(JF_EST_SERVIDOR_OK, 3000) == JF_EST_SERVIDOR_OK);
  assert(ms() - t0 < 3000);
  dormir(4200);   // past the late answer: nothing leaked into profile 2
  assert(jellyfin_fontes_colher(alvo, &lista, &n) == JF_FONTES_FALHOU && !lista);
  assert(!jellyfin_conectado());

  // Back to profile 1: token from disk; server revokes; 401 -> expired.
  perfilAtivo = 1;
  jellyfin_perfil_trocou();
  assert(jellyfin_conectado());
  free(controle("revoke"));
  jellyfin_recarregar_bibliotecas();
  assert(esperarEstado(JF_EST_EXPIROU, 5000) == JF_EST_EXPIROU);
  arq = dados_ler("jellyfin-p1.txt");
  assert(arq && strstr(arq, "token=\n") && strstr(arq, "base="));
  free(arq);

  // Quick Connect through the worker, then sign out (server logout queued).
  assert(jellyfin_entrar_quick_connect());
  assert(esperarEstado(JF_EST_CONECTADO, 8000) == JF_EST_CONECTADO);
  free(controle("reset"));
  jellyfin_esquecer();
  assert(jellyfin_estado(NULL, 0) == JF_EST_SEM_SERVIDOR);
  dados_caminho(nome, sizeof nome, "jellyfin-p1.txt");
  assert(stat(nome, &st) != 0);
  fim = ms() + 5000;
  for (;;) {
    ev = controle("events");
    if (strstr(ev, "logout") || ms() > fim) break;
    free(ev);
    dormir(50);
  }
  assert(strstr(ev, "logout"));
  free(ev);
  jellyfin_esquecer_todos();
  dados_caminho(nome, sizeof nome, "jellyfin-p2.txt");
  assert(stat(nome, &st) != 0);
  free(itens);
  printf("integration ok\n");
}

#ifdef NV_TPK_NUVIO_HOME
static const char mediaContaAnterior[] =
  "base=http://old-jellyfin.invalid:8096\n"
  "sid=0123456789abcdef0123456789abcdef\n"
  "snome=Old Jellyfin\n"
  "ver=10.0\n"
  "uid=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
  "unome=Old Jellyfin User\n"
  "dev=media-restart-jf\n"
  "token=old-jellyfin-token\n";

static void mediaJfExigirArquivoIgual(const char *esperado) {
  char *atual = dados_ler("jellyfin-p1.txt");
  assert(atual && !strcmp(atual, esperado));
  free(atual);
}

static void mediaJfCriarContaAnterior(void) {
  char caminho[1024];
  FILE *f;
  dados_caminho(caminho, sizeof caminho, "jellyfin-p1.txt");
  f = fopen(caminho, "wb"); assert(f);
  assert(fwrite(mediaContaAnterior, 1, sizeof mediaContaAnterior - 1, f) ==
         sizeof mediaContaAnterior - 1);
  assert(fclose(f) == 0);
}

static void mediaJfProbeCrash(const char *servidor, const char *dados) {
  snprintf(dirDados, sizeof dirDados, "%s", dados);
  mediaJfCriarContaAnterior();
  jellyfin_carregar();
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  assert(jellyfin_media_definir_servidor(servidor));
  assert(esperarEstado(JF_EST_SERVIDOR_OK, 5000) == JF_EST_SERVIDOR_OK);
  mediaJfExigirArquivoIgual(mediaContaAnterior);
  _exit(0);  // Simulate power loss after a successful probe and before auth.
}

static void mediaJfRestartCheck(const char *dados) {
  snprintf(dirDados, sizeof dirDados, "%s", dados);
  jellyfin_carregar();
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  assert(!strcmp(jellyfin_usuario(), "Old Jellyfin User"));
  assert(!strcmp(jellyfin_servidor_curto(), "old-jellyfin.invalid:8096"));
  mediaJfExigirArquivoIgual(mediaContaAnterior);
  jellyfin_encerrar();
  _exit(0);
}

static void mediaJfRodarFilho(const char *exe, const char *modo,
                              const char *servidor, const char *dados) {
  int status;
  pid_t pid = fork();
  assert(pid >= 0);
  if (!pid) {
    if (!strcmp(modo, "--media-probe-crash"))
      execl(exe, exe, modo, servidor, dados, (char *)NULL);
    else execl(exe, exe, modo, dados, (char *)NULL);
    _exit(127);
  }
  assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
         WEXITSTATUS(status) == 0);
}

static void mediaJfTeste(const char *exe, const char *servidor) {
  char raizDados[512], dados[768], reinicio[900], candidato[512], invalido[512];
  char caminho[1024], senha[64];
  char *antes, *resposta;
  struct stat st;
  snprintf(raizDados, sizeof raizDados, "%s", dirDados);
  snprintf(dados, sizeof dados, "%s/media-transaction-jf", raizDados);
  assert(mkdir(dados, 0700) == 0);
  snprintf(dirDados, sizeof dirDados, "%s", dados);
  mediaJfCriarContaAnterior();
  snprintf(caminho, sizeof caminho, "%s/jellyfin-p1.txt", dados);
  jellyfin_carregar();
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  assert(jellyfin_media_ativo());   // old record with no marker defaults on

  // The previous account stays durable through verification; login atomically
  // commits the new identity only after the real local authentication succeeds.
  assert(jellyfin_media_definir_servidor(servidor));
  assert(esperarEstado(JF_EST_SERVIDOR_OK, 5000) == JF_EST_SERVIDOR_OK);
  mediaJfExigirArquivoIgual(mediaContaAnterior);
  snprintf(senha, sizeof senha, "%s", "p\xc3\xa4ssw\xc3\xb6rd \"quoted\"");
  assert(jellyfin_entrar_senha("ana", senha) && !senha[0]);
  assert(esperarEstado(JF_EST_CONECTADO, 5000) == JF_EST_CONECTADO);
  antes = dados_ler("jellyfin-p1.txt");
  assert(antes && strstr(antes, "base=http://127.0.0.1:") &&
         strstr(antes, "token=pwtoken") && strstr(antes, "\nsid="));
  assert(strcmp(antes, mediaContaAnterior));
  assert(stat(caminho, &st) == 0 && (st.st_mode & 077) == 0);

  // A verification failure keeps the prior authenticated record intact.
  snprintf(invalido, sizeof invalido, "%s/not-jellyfin", servidor);
  assert(jellyfin_media_definir_servidor(invalido));
  assert(esperarEstado(JF_EST_ERRO, 5000) == JF_EST_ERRO);
  assert(jellyfin_ultimo_erro() == JF_ERR_FORMATO);
  assert(jellyfin_media_cancelar_conexao());
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  mediaJfExigirArquivoIgual(antes);

  // Wrong credentials reach the real local fake server, then roll back.
  snprintf(candidato, sizeof candidato, "%s-alias", servidor);
  assert(jellyfin_media_definir_servidor(candidato));
  assert(esperarEstado(JF_EST_SERVIDOR_OK, 5000) == JF_EST_SERVIDOR_OK);
  mediaJfExigirArquivoIgual(antes);
  snprintf(senha, sizeof senha, "%s", "wrong");
  assert(jellyfin_entrar_senha("ana", senha) && !senha[0]);
  assert(esperarEstado(JF_EST_ERRO, 5000) == JF_EST_ERRO);
  assert(jellyfin_ultimo_erro() == JF_ERR_AUTH);
  assert(jellyfin_media_cancelar_conexao());
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  mediaJfExigirArquivoIgual(antes);

  // Back/cancel during a delayed real server probe fences its late result.
  resposta = controle("slow-public?s=1"); free(resposta);
  assert(jellyfin_media_definir_servidor(candidato));
  dormir(100);
  assert(jellyfin_estado(NULL, 0) == JF_EST_VERIFICANDO);
  assert(jellyfin_media_cancelar_conexao());
  dormir(1200);
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  mediaJfExigirArquivoIgual(antes);

  // Switching profile during a delayed probe keeps the outgoing record and
  // cannot publish its result into the newly active profile.
  resposta = controle("slow-public?s=1"); free(resposta);
  assert(jellyfin_media_definir_servidor(candidato));
  dormir(100);
  perfilAtivo = 2; jellyfin_perfil_trocou();
  assert(jellyfin_estado(NULL, 0) == JF_EST_SEM_SERVIDOR);
  dormir(1200);
  assert(jellyfin_estado(NULL, 0) == JF_EST_SEM_SERVIDOR);
  mediaJfExigirArquivoIgual(antes);
  perfilAtivo = 1; jellyfin_perfil_trocou();
  assert(jellyfin_estado(NULL, 0) == JF_EST_CONECTADO);
  mediaJfExigirArquivoIgual(antes);
  free(antes);

  // Abrupt child exit after a successful probe, followed by a fresh process,
  // proves the durable previous account survives restart/interruption.
  snprintf(reinicio, sizeof reinicio, "%s/restart-jf", dados);
  assert(mkdir(reinicio, 0700) == 0);
  mediaJfRodarFilho(exe, "--media-probe-crash", servidor, reinicio);
  mediaJfRodarFilho(exe, "--media-restart-check", "", reinicio);

  snprintf(dirDados, sizeof dirDados, "%s", raizDados);
}
#endif

int main(int argc, char **argv) {
#ifdef NV_TPK_NUVIO_HOME
  if (argc == 4 && !strcmp(argv[1], "--media-probe-crash")) {
    snprintf(raiz, sizeof raiz, "%s", argv[2]);
    mediaJfProbeCrash(argv[2], argv[3]);
  }
  if (argc == 3 && !strcmp(argv[1], "--media-restart-check"))
    mediaJfRestartCheck(argv[2]);
#endif
  assert(argc == 3);
  snprintf(raiz, sizeof raiz, "%s", argv[1]);
  snprintf(base, sizeof base, "%s/jf", argv[1]);
  snprintf(dirDados, sizeof dirDados, "%s", argv[2]);
  setvbuf(stdout, NULL, _IOLBF, 0);
  testarIds();
  testarUrl();
  testarProtocolo();
  testarIntegracao();
#ifdef NV_TPK_NUVIO_HOME
  mediaJfTeste(argv[0], base);
#endif
  jellyfin_encerrar();
  printf("jellyfin: all ok\n");
  return 0;
}
