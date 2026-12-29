// Simula a cota de origem do Tizen (Web Storage/IDBFS) para testes nativos:
// falha fwrite quando o total de arquivos em NUVIO_DADOS passaria de
// NUVIO_QUOTA_CAP. Nao altera a producao; usado via LD_PRELOAD.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>

static FILE *ativo;
static const char *raiz;
static unsigned long teto;

static size_t somar(const char *p) {
  struct stat st;
  DIR *d;
  struct dirent *e;
  size_t total = 0;
  if (lstat(p, &st) != 0) return 0;
  if (S_ISREG(st.st_mode)) {
    size_t n = strlen(p);
    if (n >= 4 && !strcmp(p + n - 4, ".tmp")) return 0;
    return (size_t)st.st_size;
  }
  if (!S_ISDIR(st.st_mode)) return 0;
  d = opendir(p);
  if (!d) return 0;
  while ((e = readdir(d))) {
    char f[1200];
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (snprintf(f, sizeof f, "%s/%s", p, e->d_name) >= (int)sizeof f) continue;
    total += somar(f);
  }
  closedir(d);
  return total;
}

static FILE *abrirComCota(const char *path, const char *mode, FILE *r) {
  if (r && raiz && !strncmp(path, raiz, strlen(raiz)) && path[strlen(raiz)] == '/' &&
      (strchr(mode, 'w') || strchr(mode, 'a')))
    ativo = r;
  return r;
}

FILE *fopen(const char *path, const char *mode) {
  static FILE *(*real_fopen)(const char *, const char *);
  if (!real_fopen) real_fopen = dlsym(RTLD_NEXT, "fopen");
  return abrirComCota(path, mode, real_fopen(path, mode));
}

FILE *fopen64(const char *path, const char *mode) {
  static FILE *(*real_fopen64)(const char *, const char *);
  if (!real_fopen64) real_fopen64 = dlsym(RTLD_NEXT, "fopen64");
  return abrirComCota(path, mode, real_fopen64(path, mode));
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
  static size_t (*real_fwrite)(const void *, size_t, size_t, FILE *);
  if (!real_fwrite) real_fwrite = dlsym(RTLD_NEXT, "fwrite");
  if (stream == ativo && teto) {
    size_t bytes = size * nmemb;
    if (somar(raiz) + bytes > teto) {
      errno = ENOSPC;
      return 0;
    }
  }
  return real_fwrite(ptr, size, nmemb, stream);
}

int fclose(FILE *stream) {
  static int (*real_fclose)(FILE *);
  if (!real_fclose) real_fclose = dlsym(RTLD_NEXT, "fclose");
  if (stream == ativo) ativo = NULL;
  return real_fclose(stream);
}

__attribute__((constructor))
static void quota_iniciar(void) {
  raiz = getenv("NUVIO_DADOS");
  teto = strtoul(getenv("NUVIO_QUOTA_CAP") ? getenv("NUVIO_QUOTA_CAP") : "0", NULL, 10);
}
