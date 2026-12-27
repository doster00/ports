/* c4fix: glDrawBuffer for Westonpack's core4es (GL 3.2 core over GLES 3).
 * core4es hands out a stub for glDrawBuffer that prints "Stub3" and calls exit(1); Unity 5.3's GL core
 * renderer calls it when a camera has an image effect (Slain's CRT option). This library is what box64
 * loads as libGL (BOX64_LIBGL): it defines glDrawBuffer on top of GLES glDrawBuffers and the two
 * glXGetProcAddress entry points; everything else resolves in core4es's libGL, its DT_NEEDED.
 * Port by doster00. */
#include <dlfcn.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

__asm__(".symver dlsym,dlsym@GLIBC_2.17");

typedef unsigned int GLenum;
typedef int GLint;
typedef int GLsizei;
typedef void (*fn)(void);

#define GL_NONE 0
#define GL_FRONT_LEFT 0x0400
#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_FRONT_AND_BACK 0x0408
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_COLOR_ATTACHMENT0 0x8CE0

static void (*real_DrawBuffers)(GLsizei, const GLenum *);
static void (*real_GetIntegerv)(GLenum, GLint *);
static fn (*real_gpa)(const unsigned char *);
static fn (*real_gpa_arb)(const unsigned char *);
static int verbose;

static void *real(const char *n) { return dlsym(RTLD_NEXT, n); }

/* core4es exports few GL entry points by name (glClear: none): ask its glXGetProcAddressARB */
static void *real_gl(const char *n)
{
    if (!real_gpa_arb) real_gpa_arb = real("glXGetProcAddressARB");
    if (!real_gpa) real_gpa = real("glXGetProcAddress");
    fn (*g)(const unsigned char *) = real_gpa_arb ? real_gpa_arb : real_gpa;
    void *p = g ? (void *)g((const unsigned char *)n) : NULL;
    return p ? p : real(n);
}

void glDrawBuffer(GLenum mode)
{
    GLenum b[8];
    GLint fbo = 0;
    int n = 1;
    if (!real_DrawBuffers) {
        real_DrawBuffers = real_gl("glDrawBuffers");
        real_GetIntegerv = real_gl("glGetIntegerv");
        verbose = getenv("C4FIX_LOG") != NULL;
        if (verbose) fprintf(stderr, "c4fix: glDrawBuffers=%p glGetIntegerv=%p\n", (void *)real_DrawBuffers, (void *)real_GetIntegerv);
        if (!real_DrawBuffers || !real_GetIntegerv) return;
    }
    real_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    if (fbo == 0) {
        /* GLES: the default framebuffer takes only GL_BACK or GL_NONE */
        b[0] = (mode == GL_NONE) ? GL_NONE : GL_BACK;
    } else if (mode >= GL_COLOR_ATTACHMENT0 && mode < GL_COLOR_ATTACHMENT0 + 8) {
        /* GLES: attachment i must sit at slot i */
        n = (int)(mode - GL_COLOR_ATTACHMENT0) + 1;
        for (int i = 0; i < n - 1; i++) b[i] = GL_NONE;
        b[n - 1] = mode;
    } else if (mode == GL_NONE) {
        b[0] = GL_NONE;
    } else {
        b[0] = GL_COLOR_ATTACHMENT0;   /* GL_BACK and the like on an FBO: its first colour buffer */
    }
    if (verbose) fprintf(stderr, "c4fix: glDrawBuffer(0x%x) fbo=%d -> %d buffer(s), first 0x%x\n", mode, fbo, n, b[0]);
    real_DrawBuffers(n, b);
}

static fn pick(const unsigned char *name, fn (*next)(const unsigned char *))
{
    if (name && !strcmp((const char *)name, "glDrawBuffer")) return (fn)glDrawBuffer;
    return next ? next(name) : NULL;
}

fn glXGetProcAddress(const unsigned char *name)
{
    if (!real_gpa) real_gpa = real("glXGetProcAddress");
    return pick(name, real_gpa);
}

fn glXGetProcAddressARB(const unsigned char *name)
{
    if (!real_gpa_arb) real_gpa_arb = real("glXGetProcAddressARB");
    return pick(name, real_gpa_arb ? real_gpa_arb : real_gpa);
}
