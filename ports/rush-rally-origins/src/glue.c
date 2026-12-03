/* glue.c -- tabela EGL (sobre egl_shim/SDL) e OpenSL ES (sobre opensles_shim/SDL) */
#include <string.h>

#include "egl_shim.h"
#include "ndk.h"
#include "opensles_shim.h"
#include "util.h"

static int g_window_ready;
static EGLDisplay gl_GetDisplay(EGLNativeDisplayType d) {
  ndk_sdl_init();
  if (!g_window_ready) {
    g_window_ready = 1;
    egl_shim_create_window();
  }
  return egl_shim_GetDisplay(d);
}
static EGLBoolean gl_GetConfigs(EGLDisplay dpy, EGLConfig *c, EGLint n, EGLint *num) {
  if (c && n > 0) c[0] = (EGLConfig) "config";
  if (num) *num = 1;
  return EGL_TRUE;
}
/* atributos pedidos no último eglChooseConfig: GetConfigAttrib os devolve, para que o
 * jogo aceite a config (a superfície real, RGB888 + depth 24 + stencil 8, cobre o pedido) */
static EGLint g_req[64][2];
static int g_nreq;
static EGLBoolean gl_ChooseConfig(EGLDisplay dpy, const EGLint *attr, EGLConfig *c, EGLint n, EGLint *num) {
  static int logged;
  g_nreq = 0;
  if (attr)
    for (const EGLint *a = attr; *a != 0x3038 /* EGL_NONE */ && g_nreq < 64; a += 2) {
      g_req[g_nreq][0] = a[0];
      g_req[g_nreq][1] = a[1];
      g_nreq++;
      if (!logged) debugPrintf("[egl] ChooseConfig attr 0x%x = %d\n", a[0], a[1]);
    }
  logged = 1;
  EGLBoolean r = egl_shim_ChooseConfig(dpy, attr, c, n, num);
  debugPrintf("[egl] ChooseConfig(configs=%p, n=%d) -> %d, num=%d\n", (void *)c, n, r, num ? *num : -1);
  return r;
}
static EGLBoolean gl_GetConfigAttrib(EGLDisplay dpy, EGLConfig cfg, EGLint at, EGLint *v) {
  /* o jogo testa RENDERABLE_TYPE & ES2_BIT antes de criar o contexto (e pede um valor estranho) */
  if (at == 0x3040) { *v = 4; goto out; }
  /* MIN/MAX_SWAP_INTERVAL: o jogo monta a lista de fps (taxa/intervalo); 0 e 0 davam fps 0 -> SetFixedFDT(inf) */
  if (at == 0x303B) { *v = 1; goto out; }
  if (at == 0x303C) { *v = 2; goto out; }
  for (int i = 0; i < g_nreq; i++)
    if (g_req[i][0] == at) { *v = g_req[i][1]; goto out; }
  egl_shim_GetConfigAttrib(dpy, cfg, at, v);
  if (at == 0x3033) *v = 4 | 1;         /* SURFACE_TYPE: WINDOW|PBUFFER */
  else if (at == 0x3040) *v = 4;        /* RENDERABLE_TYPE: ES2 */
  else if (at == 0x3028) *v = 1;        /* CONFIG_ID */
  else if (at == 0x302E) *v = 0;        /* NATIVE_VISUAL_ID */
  else if (at == 0x3027) *v = 0x3038;   /* CONFIG_CAVEAT: NONE */
out:
  debugPrintf("[egl] GetConfigAttrib(0x%x) -> %d\n", at, *v);
  return EGL_TRUE;
}
static EGLContext gl_CreateContext(EGLDisplay d, EGLConfig c, EGLContext s, const EGLint *a) {
  EGLContext r = egl_shim_CreateContext(d, c, s, a);
  debugPrintf("[egl] CreateContext(share=%p) -> %p\n", s, r);
  return r;
}
static EGLBoolean gl_MakeCurrent(EGLDisplay d, EGLSurface dr, EGLSurface rd, EGLContext c) {
  static int n;
  EGLBoolean r = egl_shim_MakeCurrent(d, dr, rd, c);
  if (n++ < 20) debugPrintf("[egl] MakeCurrent(draw=%p, ctx=%p) -> %d\n", dr, c, r);
  return r;
}
static EGLBoolean gl_QuerySurface(EGLDisplay d, EGLSurface s, EGLint a, EGLint *v) {
  EGLBoolean r = egl_shim_QuerySurface(d, s, a, v);
  debugPrintf("[egl] QuerySurface(0x%x) -> %d\n", a, v ? *v : -1);
  return r;
}
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <GLES2/gl2.h>
#include <SDL2/SDL.h>
/* Captura própria (kmsgrab não funciona no R36S): o teste cria /tmp/rrshot.req com um rótulo;
 * o próximo eglSwapBuffers lê o framebuffer 0 e grava /tmp/rrtest/shot-<rótulo>.rgb (rgb24, de cima p/ baixo). */
static void maybe_screenshot(void) {
  static int checks;
  if ((checks++ & 7) || access("/tmp/rrshot.req", F_OK)) return;
  char tag[32] = "x";
  FILE *f = fopen("/tmp/rrshot.req", "r");
  if (f) { if (fscanf(f, "%31s", tag) != 1) strcpy(tag, "x"); fclose(f); }
  unlink("/tmp/rrshot.req");
  int w = 0, h = 0;
  SDL_Window *win = SDL_GL_GetCurrentWindow();
  if (win) SDL_GL_GetDrawableSize(win, &w, &h);
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return;
  GLint fbo = 0, pack = 4;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
  glGetIntegerv(GL_PACK_ALIGNMENT, &pack);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  unsigned char *px = malloc((size_t)w * h * 4);
  if (px) {
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    char path[96];
    snprintf(path, sizeof path, "/tmp/rrtest/shot-%s.rgb", tag);
    FILE *o = fopen(path, "wb");
    if (o) {
      unsigned char *row = malloc((size_t)w * 3);
      for (int y = h - 1; y >= 0 && row; y--) {
        const unsigned char *src = px + (size_t)y * w * 4;
        for (int x = 0; x < w; x++) { row[x * 3] = src[x * 4]; row[x * 3 + 1] = src[x * 4 + 1]; row[x * 3 + 2] = src[x * 4 + 2]; }
        fwrite(row, 1, (size_t)w * 3, o);
      }
      free(row);
      fclose(o);
      debugPrintf("[shot] %s %dx%d\n", path, w, h);
    }
    free(px);
  }
  glPixelStorei(GL_PACK_ALIGNMENT, pack);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
}

static EGLBoolean gl_SwapBuffers(EGLDisplay d, EGLSurface s) {
  static int frames;
  static struct timespec t0;
  maybe_screenshot();
  EGLBoolean r = egl_shim_SwapBuffers(d, s);
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  if (!t0.tv_sec) t0 = t;
  frames++;
  double el = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
  if (el >= 5.0) {
    long rss = 0;
    FILE *f = fopen("/proc/self/statm", "r");
    if (f) { long v; if (fscanf(f, "%ld %ld", &v, &rss) != 2) rss = 0; fclose(f); }
    debugPrintf("[fps] %.1f rss %ld MB\n", frames / el, rss * 4 / 1024);
    opensles_shim_stats();
    { extern void shadercache_stats(void); shadercache_stats(); }
    frames = 0;
    t0 = t;
  }
  return r;
}
static EGLBoolean gl_DestroySurface(EGLDisplay d, EGLSurface s) {
  debugPrintf("[egl] DestroySurface(%p)\n", s);
  return egl_shim_DestroySurface(d, s);
}
static EGLBoolean gl_DestroyContext(EGLDisplay d, EGLContext c) {
  debugPrintf("[egl] DestroyContext(%p)\n", c);
  return egl_shim_DestroyContext(d, c);
}

#define E(n, f) {n, (void *)(f)}
static const struct { const char *n; void *a; } tab[] = {
  E("eglGetDisplay", gl_GetDisplay), E("eglInitialize", egl_shim_Initialize),
  E("eglTerminate", egl_shim_Terminate), E("eglChooseConfig", gl_ChooseConfig),
  E("eglGetConfigs", gl_GetConfigs), E("eglGetConfigAttrib", gl_GetConfigAttrib),
  E("eglCreateWindowSurface", egl_shim_CreateWindowSurface),
  E("eglCreatePbufferSurface", egl_shim_CreatePbufferSurface),
  E("eglCreateContext", gl_CreateContext), E("eglMakeCurrent", gl_MakeCurrent),
  E("eglSwapBuffers", gl_SwapBuffers), E("eglDestroySurface", gl_DestroySurface),
  E("eglDestroyContext", gl_DestroyContext), E("eglQuerySurface", gl_QuerySurface),
  E("eglGetError", egl_shim_GetError), E("eglGetProcAddress", egl_shim_GetProcAddress),
  E("eglBindAPI", egl_shim_BindAPI), E("eglQueryString", egl_shim_QueryString),
  E("eglSwapInterval", egl_shim_SwapInterval), E("eglGetCurrentContext", egl_shim_GetCurrentContext),
  E("eglGetCurrentSurface", egl_shim_GetCurrentSurface), E("eglSurfaceAttrib", egl_shim_SurfaceAttrib),
};

void *egl_resolve(const char *name) {
  if (strncmp(name, "egl", 3)) return NULL;
  for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++)
    if (!strcmp(tab[i].n, name)) return tab[i].a;
  debugPrintf("[egl] função EGL sem implementação: %s\n", name);
  return NULL;
}

void *sles_resolve(const char *name) {
  if (!strcmp(name, "slCreateEngine")) return (void *)slCreateEngine_shim;
  if (!strcmp(name, "SL_IID_ENGINE")) return (void *)&sl_IID_ENGINE;
  if (!strcmp(name, "SL_IID_PLAY")) return (void *)&sl_IID_PLAY;
  if (!strcmp(name, "SL_IID_VOLUME")) return (void *)&sl_IID_VOLUME;
  if (!strcmp(name, "SL_IID_BUFFERQUEUE")) return (void *)&sl_IID_BUFFERQUEUE;
  if (!strcmp(name, "SL_IID_PLAYBACKRATE")) return (void *)&sl_IID_EFFECTSEND; /* stub */
  return NULL;
}
