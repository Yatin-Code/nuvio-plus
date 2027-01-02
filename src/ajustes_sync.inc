// Portable C preferences have their own versioned section. Web keys keep
// their original types; unknown web features survive the textual merge.
static int ajustePortavel(int op) {
  if (OPCOES[op].tipo != OP_ESCOLHA && OPCOES[op].tipo != OP_NUMERO) return 0;
  if (ajLegendaPrincipal(op)) return 1;
  if (!CHAVE[op] || CHAVE[op][0] == '-') return 0;
  switch (op) {
    // Experimental DV7 conversion stays on this TV, outside account sync.
    case AJ_DV7: return 0;
    case AJ_AMPLIAR_UI: case AJ_RESOLUCAO: case AJ_TEX_MB: case AJ_QUALIDADE_IMG:
    case AJ_GPU_EFEITOS: case AJ_ITENS_FILEIRA:
    case AJ_TAMANHO_UI: case AJ_TAMANHO_AJUSTES: case AJ_ESCALA_TEXTO:
    case AJ_INTERFACE_MODO: case AJ_MIC_BUSCA: case AJ_TECLADO_ANDROID:
    case AJ_HDR_INTERFACE: case AJ_HDR_UI: case AJ_ESMAECER: case AJ_BRILHO_PLAYER:
    case AJ_PROPORCAO_PADRAO: case AJ_LOGO_TRAILER:
    case AJ_DV: case AJ_ATMOS:
    case AJ_DTS_AC3: case AJ_DV_MKV: case AJ_TRAILER_ZOOM_TPK:
    case AJ_CACHE_SEEK: case AJ_BUFFER: case AJ_LEG_SYNC_AUDIO:
    case AJ_RETOMADA_MORNA: case AJ_MANTER_PRAZO: case AJ_MANTER_VIDEO:
    case AJ_PLAYER_EXTERNO: case AJ_PLAYER_ANIME:
    case AJ_P2P_LIGADO: case AJ_P2P_LIMITE: case AJ_P2P_DESTINO:
    case AJ_JF_LIGADO: case AJ_POSTER_PROV:
    // T065: as telas dos pôsteres sao desta TV (o web guarda UMA lista;
    // a ponte com customPosterEnabledScreens fica para o lote S129).
    case AJ_PP_TELA_HOME: case AJ_PP_TELA_CW: case AJ_PP_TELA_COLECOES:
    case AJ_PP_TELA_BIBLIOTECA: case AJ_PP_TELA_BUSCA: case AJ_PP_TELA_DETALHE:
    case AJ_PP_TELA_RECOMENDA:
    // S230: a ponte com subtitle_strip_sdh (secao player do blob) fica para
    // o lote T071; por ora a escolha e desta TV.
    case AJ_LEG_SDH:
    // S202/S203: indices de pct/min ficam locais ate existir ponte numerica float *_v2.
    case AJ_PROXIMO_LIMIAR_PCT: case AJ_PROXIMO_LIMIAR_MIN:
    // S221: indice 0..4 (2..6) fica local ate existir ponte numerica com offset.
    case AJ_AINDA_LIMIAR:
    // S194: chapterTitleEnabled fica local (Android keeps it on the device).
    case AJ_CAPITULO_TITULO:
    // S224: autoSyncToleranceMs fica local por perfil (fora de player_settings).
    case AJ_LEG_SYNC_TOLERANCIA:
    case AJ_LIVETV_RES: case AJ_LIVETV_FORMATO: case AJ_LIVETV_ESPERA:
    case AJ_LIVETV_MODO: case AJ_LIVETV_PROXY: case AJ_LIVETV_SUGERIR:
    case AJ_EPG_MEMORIA:
    case AJ_ENVIO_AUTO: case AJ_MEDIDOR: case AJ_ESTAT_TAMANHO: case AJ_ESTAT_LADO:
    case AJ_VIDRO_QUALIDADE: case AJ_ICONE_APP: case AJ_LOGO_APP: case AJ_ABERTURA:
      return 0;
    default: return 1;
  }
}

#include "ajustes_device.inc"
#include "jsraiz.h"
#include <ctype.h>
#include <strings.h>

// ECMAScript String.trim whitespace, encoded as UTF-8 by js_cadeia.
static size_t ratingsEspaco(const unsigned char *s) {
  if (*s == 0x20 || (*s >= 0x09 && *s <= 0x0d)) return 1;
  if (s[0] == 0xc2 && s[1] == 0xa0) return 2;
  if (s[0] == 0xe1 && s[1] == 0x9a && s[2] == 0x80) return 3;
  if (s[0] == 0xe2 && s[1] == 0x80 &&
      ((s[2] >= 0x80 && s[2] <= 0x8a) || s[2] == 0xa8 || s[2] == 0xa9 || s[2] == 0xaf)) return 3;
  if (s[0] == 0xe2 && s[1] == 0x81 && s[2] == 0x9f) return 3;
  if (s[0] == 0xe3 && s[1] == 0x80 && s[2] == 0x80) return 3;
  if (s[0] == 0xef && s[1] == 0xbb && s[2] == 0xbf) return 3;
  return 0;
}

// Reference trakt_settings.rating_source is profile-scoped. An absent or
// empty feature leaves the current value alone; a nonempty feature with no
// valid source means Off. No allocation failure may invent a new choice.
static int ratingsContaLer(const char *json, int *out) {
  const char *end, *features, *featureEnd, *feature, *rootEnd, *value, *valueEnd, *type, *p, *ignored;
  int found;
  char *text, *first, *last; size_t size;
  int source = 0;
  if (!json || !out || *json != '{' || !(rootEnd = js_fim(json)) ||
      rootEnd <= json || rootEnd[-1] != '}') return -1;
  for (p = rootEnd; *p; p++) if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') return -1;
  found = ajJsonGetChecked(json, rootEnd, "features", &features, &ignored);
  if (found <= 0) return found;
  if (!features || *features != '{' || !(end = js_fim(features)) || end > rootEnd || end[-1] != '}') return -1;
  found = ajJsonGetChecked(features, end, "trakt_settings", &feature, &ignored);
  if (found <= 0) return found;
  if (!feature || *feature != '{' || !(featureEnd = js_fim(feature)) || featureEnd > end || featureEnd[-1] != '}') return -1;
  p = feature + 1; while (p < featureEnd && (unsigned char)*p <= ' ') p++;
  if (p < featureEnd && *p == '}') return 0; // empty feature
  if (p >= featureEnd || *p != '"') return -1; // malformed feature
  found = ajJsonGetChecked(feature, featureEnd, "rating_source", &value, &ignored);
  if (found < 0) return -1;
  if (!found) value = NULL;
  if (value && *value == '{') {
    valueEnd = js_fim(value);
    if (!valueEnd || valueEnd > featureEnd || valueEnd[-1] != '}') return -1;
    found = ajJsonGetChecked(value, valueEnd, "type", &type, &ignored);
    if (found < 0) return -1;
    if (!found) type = NULL;
    found = ajJsonGetChecked(value, valueEnd, "value", &p, &ignored);
    if (found < 0) return -1;
    if (!found) p = NULL;
    value = type && *type == '"' && p ? p : NULL;
  }
  if (value && *value == '"') {
    valueEnd = depoisElemento(value);
    if (!valueEnd || valueEnd > featureEnd) return -1;
    // js_cadeia returns a C string; embedded JSON NUL must not truncate an
    // invalid provider into a valid prefix.
    for (p = value + 1; p + 1 < valueEnd; p++) {
      if (*p == '\\' && p + 1 < valueEnd - 1) {
        p++;
        if (*p == 'u' && p + 4 < valueEnd && !memcmp(p + 1, "0000", 4)) { *out = 0; return 1; }
      }
    }
    size = (size_t)(valueEnd - value) + 1;
    text = malloc(size); if (!text) return -1;
    text[0] = 0;
    if (!js_cadeia_exata(value, text, size)) { free(text); return -1; }
    first = text;
    { size_t space; while ((space = ratingsEspaco((const unsigned char *)first)) != 0) first += space; }
    last = first; p = first;
    while (*p) {
      size_t space = ratingsEspaco((const unsigned char *)p);
      if (space) p += space;
      else { p++; last = (char *)p; }
    }
    *last = 0;
    if (!strcasecmp(first, "trakt")) source = 1;
    else if (!strcasecmp(first, "simkl")) source = 2;
    else if (!strcasecmp(first, "mdblist")) source = 3;
    free(text);
  }
  *out = source;
  return 1;
}

// Encode Off explicitly: the reference importer accepts an empty source, while
// omitting it can revive an older provider from the account blob.
static int ratingsContaMesclar(const char *base, int selected, char **out) {
  static const char *const names[] = { "", "trakt", "simkl", "mdblist" };
  const char *end, *features, *featureEnd, *feature, *ignored;
  int found;
  char patch[160], *merged;
  if (out) *out = NULL;
  if (!out || !base || *base != '{' || selected < 0 || selected > 3 ||
      !(end = js_fim(base)) || end <= base || end[-1] != '}') return -1;
  for (const char *p = end; *p; p++) if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') return -1;
  found = ajJsonGetChecked(base, end, "features", &features, &ignored);
  if (found < 0) return -1;
  if (found) {
    if (*features != '{' || !(featureEnd = js_fim(features)) || featureEnd > end || featureEnd[-1] != '}') return -1;
    found = ajJsonGetChecked(features, featureEnd, "trakt_settings", &feature, &ignored);
    if (found < 0) return -1;
    if (found) {
      const char *last;
      if (*feature != '{' || !(last = js_fim(feature)) || last > featureEnd || last[-1] != '}') return -1;
    }
  }
  snprintf(patch, sizeof patch, "{\"features\":{\"trakt_settings\":{\"rating_source\":{\"type\":\"string\",\"value\":\"%s\"}}}}", names[selected]);
  merged = ajJsonMerge(base, end, patch, patch + strlen(patch));
  if (!merged) return -1;
  if (!strcmp(merged, base)) { free(merged); return 0; }
  *out = merged; return 1;
}

static void ajustesArquivoSync(int k, char *nome, size_t tam) {
  if (k == 0) snprintf(nome, tam, "fonteregra.txt");
  else if (k == 1) snprintf(nome, tam, "fileirasui-p%d.txt", perfis_ativo());
  else ajustes_provedores_arquivo(nome, (unsigned)tam, "fontefalha");
}

// Detect local edits without hex encoding, JSON serialization or merging.
// Include file contents (not mtimes: several edits can happen in one tick).
static void ajustesHashBytes(unsigned long long *h, const void *data, size_t n) {
  const unsigned char *p = data;
  for (size_t i = 0; i < n; i++) { *h ^= p[i]; *h *= 1099511628211ULL; }
}
unsigned long long ajustes_sync_hash(void) {
  unsigned long long h = 1469598103934665603ULL;
  for (int i = 0; i < AJ_N; i++) if (ajustePortavel(i) || ajusteAparelho(i)) {
    int v = ajLegendaPrincipal(i) ? ajLegendaValor(i) : valor[i];
    ajustesHashBytes(&h, &v, sizeof v);
  }
  ajustesHashBytes(&h, notaFontes, sizeof notaFontes);
  int extra[] = {memoriaEscolhida, bibliotecaFonteEscolhida, idiomaFonteGravada};
  ajustesHashBytes(&h, extra, sizeof extra);
  for (int k = 0; k < 3 + AJ_DEVICE_FILES; k++) {
    char name[128] = "";
    if (k < 3) ajustesArquivoSync(k, name, sizeof name);
    else ajusteDeviceFile(k - 3, name, sizeof name);
    char *s = *name ? dados_ler(name) : NULL;
    int present = s != NULL;
    ajustesHashBytes(&h, &present, sizeof present);
    if (s) { ajustesHashBytes(&h, s, strlen(s)); free(s); }
  }
  return h;
}

static char *ajustesExtras(void) {
  Jsw w;
  jsw_iniciar(&w); jsw_obj_ini(&w);
  jsw_chave(&w, "values"); jsw_obj_ini(&w);
  for (int i = 0; i < AJ_N; i++) if (ajustePortavel(i) && !ajusteAparelho(i)) {
    char key[96]; snprintf(key, sizeof key, "c_%s", CHAVE[i]);
    jsw_ci(&w, key, ajLegendaPrincipal(i) ? ajLegendaValor(i) : valor[i]);
  }
  jsw_obj_fim(&w);
  // These stores contain preferences only, never credentials. Filter legacy
  // row IDs derived from addon URLs: those can contain embedded tokens.
  for (int k = 0; k < 3; k++) {
    char nome[128] = "", key[24];
    ajustesArquivoSync(k, nome, sizeof nome);
    char *t = NULL;
    if (nome[0] && dados_ler_verificado(nome, &t) < 0) { w.erro = 1; break; }
    snprintf(key, sizeof key, "store%d", k);
    if (k == 1 && t) {
      ajusteFileirasCampos(t, 0);
      char *out = t;
      for (char *p = t; *p;) {
        char *end = strchr(p, '\n');
        size_t n = end ? (size_t)(end + 1 - p) : strlen(p);
        const char *id = !strncmp(p, "linha ", 6) ? p + 6 :
                         !strncmp(p, "hero ", 5) ? p + 5 :
                         !strncmp(p, "visibilidade ", 13) ? p + 13 :
                         !strncmp(p, "addvence ", 9) ? p + 9 :
                         !strncmp(p, "nova ", 5) ? p + 5 :
                         !strncmp(p, "ordemfileira ", 13) ? p + 13 : NULL;
        int safe = 1;
        if (id) for (const char *q = id; q < p + n && *q != '\t' && *q != ' ' && *q != '\n'; q++)
          if (strchr(":/@?%=&", *q)) safe = 0;
        if (safe) { memmove(out, p, n); out += n; }
        p += n;
      }
      *out = 0;
    }
    // Hex keeps newlines/tabs exact with the shared display-text JSON reader.
    ajusteHex(&w, key, t ? t : ""); free(t);
  }
  jsw_obj_fim(&w);
  const char *json = jsw_texto_final(&w);
  char *out = json ? strdup(json) : NULL;
  jsw_livre(&w); return out;
}

static int ajustesExtrasAplicar(const char *json, const char *web) {
  const char *a, *b, *v, *f;
  const char *webEnd = web + strlen(web);
  // Resolve device fields and provider scope before choosing shared filenames.
  int mudou = ajustesDeviceAplicar(json);
  if (mudou < 0) return -1;
  if (!acharValor(json, json + strlen(json), "c_settings_v1", &a, &b) || *a != '{' ||
      !acharValor(a, b, "values", &v, &f) || *v != '{') return mudou;
  if (ajustesSnapshotAtual() < 0) return -1;
  for (int i = 0; i < AJ_N; i++) if (ajustePortavel(i) && !ajusteAparelho(i)) {
    const char *p, *end;
    char key[96];
    snprintf(key, sizeof key, "c_%s", CHAVE[i]);
    if (!acharValor(v, f, key, &p, &end) || p == end) continue;
    char *tail; long num = strtol(p, &tail, 10);
    if (tail != end || num < INT_MIN || num > INT_MAX) continue;
    // Web edits win overlapping choices; C-only accents have no web value.
    if (!somenteDesteAparelho(i) &&
        !(i == AJ_TEMA && num >= AJ_N_TEMAS && num < AJ_N_TEMAS_OPC)) {
      camelParaSnake(chaveConta(i), key, sizeof key);
#ifdef NV_TPK_NUVIO_HOME
      if (i == AJ_AMOLED_MODE || i == AJ_AMOLED_SURFACES) {
        int amoled = amoledContaValor(web, webEnd, i, &p, &end);
        if (amoled < 0) return -1;
        if (amoled) continue;
      } else
#endif
      if (acharValor(web, webEnd, key, &p, &end) ||
          acharValor(web, webEnd, chaveConta(i), &p, &end)) continue;
    }
    int novo = limita(i, (int)num);
    if (ajLegendaPrincipal(i)) { if (novo != ajLegendaValor(i)) mudou += ajLegendaDefinir(i, novo); }
    else if (valor[i] != novo) { valor[i] = novo; mudou++; }
  }
  for (int k = 0; k < 3; k++) {
    char key[24], nome[128] = "";
    snprintf(key, sizeof key, "store%d", k);
    if (!acharValor(a, b, key, &v, &f) || *v != '"') continue;
    int decodeError = 0;
    char *t = ajusteUnhex(v, f, &decodeError);
    if (decodeError) return -1;
    if (t) {
      ajustesArquivoSync(k, nome, sizeof nome);
      // Overlay only device fields, never replace newer shared rows.
      if (k == 1) {
        char *device = NULL;
        if (dados_ler_verificado(nome, &device) < 0) { free(t); return -1; }
        char *merged = ajusteFileirasMesclar(t, device);
        free(device); free(t); t = merged;
        if (!t) return -1;
      }
      char *old = NULL;
      if (nome[0] && dados_ler_verificado(nome, &old) < 0) { free(t); return -1; }
      int changed = !old || strcmp(old, t);
      free(old);
      if (nome[0] && changed) {
        if (!dados_gravar(nome, t)) { free(t); return -1; }
        if (k == 0) fonteregra_carregar();
        else if (k == 1) fil_recarregar();
        else fontefalha_config_ler();
        mudou++;
      }
    }
    free(t);
  }
  aplicarIdioma(AJ_LEG_LINGUA); aplicarIdioma(AJ_LEG_LINGUA2);
  aplicarIdioma(AJ_AUD_LINGUA); aplicarIdioma(AJ_AUD_LINGUA2);
  if (valor[AJ_IDIOMA] == 0) idiomaEscolhido();
  txt_definir_fonte_interface((TxtFamilia)valor[AJ_FONTE_UI]);
  if (mudou) gravar();
  return mudou;
}

int ajustes_mesclar_blob(const char *base, char **saida) {
  char *web = NULL, *ext;
  if (saida) *saida = NULL;
  if (!base || !*base || !saida || *base != '{') return 0;
  int n = ajustesMesclarWeb(base, &web);
  if (n < 0) { free(web); return 0; }
#ifdef NV_TPK_NUVIO_HOME
  // Export the two profile theme booleans even when an older account blob
  // lacks them. Never replace a non-object feature or an unknown value.
  {
    const char *input = web ? web : base, *end = js_fim(input);
    const char *features = NULL, *featuresEnd = NULL, *theme = NULL, *themeEnd = NULL;
    const char *v, *f;
    int haveFeatures = end ? ajJsonGetChecked(input, end, "features", &features, &featuresEnd) : -1;
    int haveTheme = 0, haveMode = 0, haveSurfaces = 0;
    if (haveFeatures < 0) { free(web); return 0; }
    if (haveFeatures && *features == '{')
      haveTheme = ajJsonGetChecked(features, featuresEnd, "theme_settings", &theme, &themeEnd);
    if (haveTheme < 0) { free(web); return 0; }
    if (end && (!haveFeatures || *features == '{') && (!haveTheme || *theme == '{')) {
      if (haveTheme) {
        haveMode = ajJsonGetChecked(theme, themeEnd, "amoled_mode", &v, &f);
        haveSurfaces = ajJsonGetChecked(theme, themeEnd, "amoled_surfaces_mode", &v, &f);
        if (haveMode < 0 || haveSurfaces < 0) { free(web); return 0; }
      }
      int missingMode = !haveMode;
      int missingSurfaces = !haveSurfaces;
      if (missingMode || missingSurfaces) {
        char patch[256];
        snprintf(patch, sizeof patch, "{\"features\":{\"theme_settings\":{%s%s%s%s%s}}}",
                 missingMode ? "\"amoled_mode\":{\"type\":\"boolean\",\"value\":" : "",
                 missingMode ? (ajustes_amoled_mode() ? "true}" : "false}") : "",
                 missingMode && missingSurfaces ? "," : "",
                 missingSurfaces ? "\"amoled_surfaces_mode\":{\"type\":\"boolean\",\"value\":" : "",
                 missingSurfaces ? (ajustes_amoled_surfaces_mode() ? "true}" : "false}") : "");
        char *added = ajJsonMerge(input, end, patch, patch + strlen(patch));
        if (!added) { free(web); return 0; }
        free(web); web = added; n++;
      }
    }
  }
#endif
  { char *ratings = NULL;
    int changed = ratingsContaMesclar(web ? web : base, valor[AJ_RATINGS_FONTE], &ratings);
    if (changed < 0) { free(web); return 0; }
    if (changed && ratings) { free(web); web = ratings; n += changed; }
  }
  const char *src = web ? web : base, *fim = js_fim(src);
  if (!fim || fim <= src + 1 || fim[-1] != '}' || !(ext = ajustesExtras())) { free(web); return 0; }
  Jsw patch; jsw_iniciar(&patch); jsw_obj_ini(&patch);
  jsw_chave(&patch, "c_settings_v1"); jsw_bruto(&patch, ext); free(ext);
  const char *id = dados_aparelho_id();
  if (*id) {
    char *device = ajustesDeviceSnapshot();
    if (!device) { jsw_livre(&patch); free(web); return 0; }
    jsw_chave(&patch, "c_devices_v1"); jsw_obj_ini(&patch);
    jsw_chave(&patch, id); jsw_bruto(&patch, device); free(device);
    jsw_obj_fim(&patch);
  }
  jsw_obj_fim(&patch);
  const char *p = jsw_texto_final(&patch);
  char *merged = p ? ajJsonMerge(src, fim, p, p + strlen(p)) : NULL;
  jsw_livre(&patch);
  if (!merged) { free(web); return 0; }
  if (!strcmp(merged, src)) { free(merged); *saida = web; return n; }
  *saida = merged; free(web);
  return n + 1;
}
