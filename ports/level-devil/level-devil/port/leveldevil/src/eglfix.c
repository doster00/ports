/* eglfix: pequena biblioteca de LD_PRELOAD para o Level Devil (Defold + Weston/crusty).
 * O GLFW do motor pega as funcoes do EGL com dlsym; aqui o dlsym e interceptado so para "eglGetConfigAttrib".
 * O GLFW so aceita configuracoes com EGL_WINDOW_BIT em EGL_SURFACE_TYPE e o bit ES2/ES3 em EGL_RENDERABLE_TYPE; a camada
 * crusty devolve outros valores. Com EGLFIX_LOG=arquivo ela registra o que o motor ve; com EGLFIX_FORCE=1 acrescenta
 * esses bits. Nao mexe em mais nada. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef int EGLBoolean;
typedef int EGLint;

#define EGL_SURFACE_TYPE 0x3033
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_WINDOW_BIT 0x0004
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_OPENGL_ES3_BIT 0x0040

static EGLBoolean (*real_cfg)(EGLDisplay, EGLConfig, EGLint, EGLint *);
static void *(*real_dlsym)(void *, const char *);
static FILE *logf_;
static int logged, init_done;

static void init(void)
{
    if (init_done) return;
    init_done = 1;
    const char *f = getenv("EGLFIX_LOG");
    if (f && *f) logf_ = fopen(f, "w");
}

static EGLBoolean my_cfg(EGLDisplay d, EGLConfig c, EGLint attr, EGLint *value)
{
    init();
    EGLBoolean r = real_cfg(d, c, attr, value);
    if (r && value) {
        EGLint before = *value;
        const char *force = getenv("EGLFIX_FORCE");
        if (force && *force == '1') {
            if (attr == EGL_SURFACE_TYPE) *value |= EGL_WINDOW_BIT;
            if (attr == EGL_RENDERABLE_TYPE) *value |= EGL_OPENGL_ES2_BIT | EGL_OPENGL_ES3_BIT;
        }
        if (logf_ && logged < 4000 && (attr == EGL_SURFACE_TYPE || attr == EGL_RENDERABLE_TYPE || attr == 0x303F || attr == 0x302E || attr == 0x3028)) {
            fprintf(logf_, "cfg=%p attr=0x%x antes=0x%x depois=0x%x\n", c, attr, before, *value);
            fflush(logf_);
            logged++;
        }
    }
    return r;
}

void *dlsym(void *handle, const char *name)
{
    if (!real_dlsym) real_dlsym = (void *(*)(void *, const char *))dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.17");
    if (!real_dlsym) return NULL;
    void *p = real_dlsym(handle, name);
    if (p && name && !strcmp(name, "eglGetConfigAttrib") && p != (void *)my_cfg) {
        real_cfg = (EGLBoolean (*)(EGLDisplay, EGLConfig, EGLint, EGLint *))p;
        return (void *)my_cfg;
    }
    return p;
}
