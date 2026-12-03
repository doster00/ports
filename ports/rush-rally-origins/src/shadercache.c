/*
 * shadercache.c -- cache de shaders compilados em disco via EGL_ANDROID_blob_cache.
 *
 * No Android o sistema dá ao driver um cache de blobs; o Rush Rally depende disso (o cache de programas do
 * próprio jogo é vazio no build Android) e sem ele recompila todos os shaders a cada abertura (~60 s no R36S).
 * Aqui o loader registra get/set que guardam cada blob num arquivo de save/shadercache/ (diretório corrente
 * = save/). RR_SHADERCACHE=0 desliga.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "util.h"

typedef long (*GetBlobFn)(const void *key, long keySize, void *value, long valueSize);
typedef void (*SetBlobFn)(const void *key, long keySize, const void *value, long valueSize);
typedef void (*SetBlobCacheFuncsFn)(void *dpy, SetBlobFn set, GetBlobFn get);

static const char *DIR_NAME = "shadercache";
static volatile unsigned g_sets, g_hits, g_misses;

static uint64_t fnv64(const void *p, long n) {
  const unsigned char *b = p;
  uint64_t h = 1469598103934665603ull;
  for (long i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
  return h;
}
static void path_for(const void *key, long ks, char *out, size_t n) {
  snprintf(out, n, "%s/%016llx-%lx.bin", DIR_NAME, (unsigned long long)fnv64(key, ks), (unsigned long)ks);
}

/* formato: int64 tamanho da chave, int64 tamanho do valor, chave, valor */
static void blob_set(const void *key, long ks, const void *val, long vs) {
  if (ks <= 0 || vs <= 0) return;
  char path[256], tmp[280];
  path_for(key, ks, path, sizeof path);
  snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)gettid());
  FILE *f = fopen(tmp, "wb");
  if (!f) return;
  int64_t h[2] = {ks, vs};
  int ok = fwrite(h, sizeof h, 1, f) == 1 && fwrite(key, 1, ks, f) == (size_t)ks && fwrite(val, 1, vs, f) == (size_t)vs;
  ok = (fclose(f) == 0) && ok;
  if (ok && rename(tmp, path) == 0) {
    if (g_sets++ < 3) debugPrintf("[shadercache] gravado %s (%ld bytes)\n", path, vs);
  } else {
    unlink(tmp);
  }
}

static long blob_get(const void *key, long ks, void *val, long vs) {
  char path[256];
  path_for(key, ks, path, sizeof path);
  FILE *f = fopen(path, "rb");
  if (!f) { g_misses++; return 0; }
  int64_t h[2];
  long ret = 0;
  if (fread(h, sizeof h, 1, f) == 1 && h[0] == ks && h[1] > 0 && h[1] < (64 << 20)) {
    void *k = malloc(ks);
    if (k && fread(k, 1, ks, f) == (size_t)ks && !memcmp(k, key, ks)) {
      ret = (long)h[1];
      /* o EGL pode perguntar só o tamanho (valueSize 0) e depois pedir de novo com buffer */
      if (val && vs >= ret && fread(val, 1, ret, f) != (size_t)ret) ret = 0;
    }
    free(k);
  }
  fclose(f);
  if (ret) g_hits++; else g_misses++;
  return ret;
}

void shadercache_register(void) {
  const char *e = getenv("RR_SHADERCACHE");
  if (e && *e == '0') { debugPrintf("[shadercache] desligado (RR_SHADERCACHE=0)\n"); return; }
  void *egl = dlopen("libEGL.so.1", RTLD_LAZY | RTLD_NOLOAD);
  if (!egl) egl = dlopen("libEGL.so.1", RTLD_LAZY);
  if (!egl) { debugPrintf("[shadercache] libEGL indisponível\n"); return; }
  void *(*gpa)(const char *) = (void *(*)(const char *))dlsym(egl, "eglGetProcAddress");
  void *(*cur)(void) = (void *(*)(void))dlsym(egl, "eglGetCurrentDisplay");
  SetBlobCacheFuncsFn fn = gpa ? (SetBlobCacheFuncsFn)gpa("eglSetBlobCacheFuncsANDROID") : NULL;
  /* libmali Linux (R36S, bifrost g31) não anuncia a extensão, mas exporta a função interna com a mesma
   * assinatura (display, set, get): guarda set em display+456 e get em +464 e repassa ao GLES */
  if (!fn) {
    fn = (SetBlobCacheFuncsFn)dlsym(egl, "egl_register_gles_blob_cache_callbacks");
    if (fn) debugPrintf("[shadercache] usando egl_register_gles_blob_cache_callbacks do libmali\n");
  }
  void *dpy = cur ? cur() : NULL;
  if (!fn || !dpy) {
    debugPrintf("[shadercache] eglSetBlobCacheFuncsANDROID=%p display=%p: sem cache\n", (void *)fn, dpy);
    return;
  }
  mkdir(DIR_NAME, 0755);
  fn(dpy, blob_set, blob_get);
  debugPrintf("[shadercache] registrado em %s/ (display %p)\n", DIR_NAME, dpy);
}

void shadercache_stats(void) {
  if (g_sets || g_hits || g_misses)
    debugPrintf("[shadercache] gravados=%u lidos=%u ausentes=%u\n", g_sets, g_hits, g_misses);
}
