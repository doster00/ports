/* rg52rot.so - LD_PRELOAD for ports that draw straight to the panel (SDL3/KMSDRM + GLES) on a portrait
 * panel (RG52 Mini: 720x1280), whose picture comes out sideways because nothing rotates it.
 *
 * The program loads libdrm/libgbm/libEGL/libGLESv2 itself (dlopen + dlsym, eglGetProcAddress), so dlsym
 * is interposed and hands out wrappers for a few functions:
 *  - DRM: the panel's modes are reported landscape (1280x720) - the program makes a landscape window - and
 *    turned back before they reach the kernel (drmModeSetCrtc).
 *  - GBM/EGL: the scanout surface stays 720x1280; eglQuerySurface reports it landscape.
 *  - GLES: while that surface is current, "framebuffer 0" is an offscreen 1280x720 framebuffer of ours;
 *    at eglSwapBuffers it is drawn rotated 90 degrees onto the real one, then presented.
 * Nothing changes when the panel is landscape. RG52ROT=0 turns it off, RG52ROT_DIR=90|270 picks the turn.
 *
 * Build: gcc -O2 -shared -fPIC -I/usr/include/libdrm -o rg52rot.so rg52rot.c -ldl -lpthread */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xf86drmMode.h>

#define LOG(...) do { fprintf(stderr, "[rg52rot] " __VA_ARGS__); fputc('\n', stderr); } while (0)

/* ---- GL / EGL (no headers needed) */
typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef unsigned char GLboolean;
typedef float GLfloat; typedef char GLchar; typedef intptr_t GLintptr; typedef intptr_t GLsizeiptr;
typedef void *EGLDisplay, *EGLSurface, *EGLContext, *EGLConfig; typedef int EGLint; typedef unsigned int EGLBoolean;
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_STENCIL_ATTACHMENT 0x8D20
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#define GL_RENDERBUFFER 0x8D41
#define GL_DEPTH24_STENCIL8 0x88F0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_VIEWPORT 0x0BA2
#define GL_SCISSOR_TEST 0x0C11
#define GL_BLEND 0x0BE2
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_CULL_FACE 0x0B44
#define GL_DITHER 0x0BD0
#define GL_RASTERIZER_DISCARD 0x8C89
#define GL_SAMPLE_ALPHA_TO_COVERAGE 0x809E
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_ARRAY_BUFFER 0x8892
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#define GL_SAMPLER_BINDING 0x8919
#define GL_COLOR_WRITEMASK 0x0C23
#define GL_STATIC_DRAW 0x88E4
#define GL_FLOAT 0x1406
#define GL_TRIANGLE_STRIP 0x0005
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_LINK_STATUS 0x8B82
#define GL_BACK 0x0405
#define GL_COLOR 0x1800
#define GL_DEPTH 0x1801
#define GL_STENCIL 0x1802
#define GL_COLOR_BUFFER_BIT 0x4000
#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056

static void *(*real_dlsym)(void *, const char *);
static void *(*real_egpa)(const char *);
static void *g_gles;   /* the GLES library the program opened */
static int g_on = -1, g_dir = 90, g_glon = 1;
static long c_setcrtc;
static int g_trace;

#if defined(__aarch64__) && defined(__GLIBC__)
extern __typeof__(dlvsym) rg52_dlvsym;
__asm__(".symver rg52_dlvsym,dlvsym@GLIBC_2.17");
#else
#define rg52_dlvsym dlvsym
#endif

static void init_real(void)
{
    if (real_dlsym) return;
    real_dlsym = rg52_dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.34");
    if (!real_dlsym) real_dlsym = rg52_dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.17");   /* aarch64 */
    if (!real_dlsym) real_dlsym = rg52_dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.4");    /* armhf */
    const char *e = getenv("RG52ROT");
    g_on = !(e && *e == '0');
    e = getenv("RG52ROT_TRACE");
    g_trace = e && *e == '1';
    e = getenv("RG52ROT_GL");
    g_glon = !(e && *e == '0');
    e = getenv("RG52ROT_DIR");
    if (e && !strcmp(e, "270")) g_dir = 270;
}

/* the real function behind a wrapper, filled when the program looks it up */
#define REAL(name) static void *r_##name
REAL(drmModeGetConnector); REAL(drmModeGetConnectorCurrent); REAL(drmModeGetCrtc); REAL(drmModeSetCrtc);
REAL(gbm_surface_create); REAL(gbm_surface_create_with_modifiers); REAL(gbm_surface_create_with_modifiers2);
REAL(eglCreateWindowSurface); REAL(eglCreatePlatformWindowSurface); REAL(eglCreatePlatformWindowSurfaceEXT);
REAL(eglQuerySurface); REAL(eglMakeCurrent); REAL(eglSwapBuffers); REAL(eglSwapBuffersWithDamageKHR);
REAL(eglSwapBuffersWithDamageEXT); REAL(eglGetCurrentContext);
REAL(glBindFramebuffer); REAL(glGetIntegerv); REAL(glInvalidateFramebuffer); REAL(glDiscardFramebufferEXT);
REAL(glDrawBuffers); REAL(glReadBuffer);

static void *gl(const char *n)
{
    void *p = NULL;
    if (g_gles) p = real_dlsym(g_gles, n);
    if (!p) p = real_dlsym(RTLD_NEXT, n);
    if (!p && real_egpa) p = real_egpa(n);
    if (!p) LOG("no %s", n);
    return p;
}

/* ---- DRM: the panel reported landscape */
static int g_portrait;              /* the panel's own mode is taller than wide */
static uint16_t g_pw, g_ph;          /* the panel's own size */
static void swap_mode(drmModeModeInfo *m)
{
    uint16_t t = m->hdisplay; m->hdisplay = m->vdisplay; m->vdisplay = t;
}
static drmModeConnectorPtr connector_fix(drmModeConnectorPtr c)
{
    if (!c || !g_on) return c;
    for (int i = 0; i < c->count_modes; i++) {
        drmModeModeInfo *m = &c->modes[i];
        if (m->vdisplay > m->hdisplay) {
            if (!g_portrait) { g_portrait = 1; g_pw = m->hdisplay; g_ph = m->vdisplay; LOG("portrait panel %ux%u: reported %ux%u", g_pw, g_ph, g_ph, g_pw); }
            swap_mode(m);
        }
    }
    uint32_t t = c->mmWidth; c->mmWidth = c->mmHeight; c->mmHeight = t;
    return c;
}
static drmModeConnectorPtr w_drmModeGetConnector(int fd, uint32_t id)
{ return connector_fix(((drmModeConnectorPtr (*)(int, uint32_t))r_drmModeGetConnector)(fd, id)); }
static drmModeConnectorPtr w_drmModeGetConnectorCurrent(int fd, uint32_t id)
{ return connector_fix(((drmModeConnectorPtr (*)(int, uint32_t))r_drmModeGetConnectorCurrent)(fd, id)); }
static drmModeCrtcPtr w_drmModeGetCrtc(int fd, uint32_t id)
{
    drmModeCrtcPtr c = ((drmModeCrtcPtr (*)(int, uint32_t))r_drmModeGetCrtc)(fd, id);
    if (c && g_on && c->mode.vdisplay > c->mode.hdisplay) {
        swap_mode(&c->mode);
        uint32_t t = c->width; c->width = c->height; c->height = t;
    }
    return c;
}
static int w_drmModeSetCrtc(int fd, uint32_t crtc, uint32_t fb, uint32_t x, uint32_t y, uint32_t *conn, int n, drmModeModeInfoPtr mode)
{
    drmModeModeInfo m;
    if (mode && g_portrait && mode->hdisplay > mode->vdisplay) { m = *mode; swap_mode(&m); mode = &m; }
    c_setcrtc++;
    return ((int (*)(int, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *, int, drmModeModeInfoPtr))r_drmModeSetCrtc)(fd, crtc, fb, x, y, conn, n, mode);
}

/* SDL3's atomic path puts the (landscape) mode and window size into its commit and the kernel refuses it
 * for the portrait buffer; SDL then drops the frame without giving the buffer back (3.5 MB a frame until
 * the memory runs out). Saying "no atomic" sends it down the legacy path (SetCrtc once, then page flips). */
REAL(drmSetClientCap);
static int w_drmSetClientCap(int fd, uint64_t cap, uint64_t value)
{
    if (cap == 3 /* DRM_CLIENT_CAP_ATOMIC */) { LOG("atomic modesetting declined (legacy page flips)"); return -1; }
    return ((int (*)(int, uint64_t, uint64_t))r_drmSetClientCap)(fd, cap, value);
}

/* ---- GBM / EGL: the scanout surface stays portrait */
#define MAXS 8
static void *g_gbm_surf[MAXS]; static EGLSurface g_egl_surf[MAXS];
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static int swapped_size(uint32_t *w, uint32_t *h)
{
    if (!g_portrait || *w != g_ph || *h != g_pw) return 0;
    *w = g_pw; *h = g_ph;
    return 1;
}
static void note_gbm(void *s) { pthread_mutex_lock(&g_mu); for (int i = 0; i < MAXS; i++) if (!g_gbm_surf[i]) { g_gbm_surf[i] = s; break; } pthread_mutex_unlock(&g_mu); }
static int is_gbm(void *s) { int r = 0; pthread_mutex_lock(&g_mu); for (int i = 0; i < MAXS; i++) if (s && g_gbm_surf[i] == s) r = 1; pthread_mutex_unlock(&g_mu); return r; }
static void note_egl(EGLSurface s) { pthread_mutex_lock(&g_mu); for (int i = 0; i < MAXS; i++) if (!g_egl_surf[i]) { g_egl_surf[i] = s; break; } pthread_mutex_unlock(&g_mu); }
static int is_ours(EGLSurface s) { int r = 0; pthread_mutex_lock(&g_mu); for (int i = 0; i < MAXS; i++) if (s && g_egl_surf[i] == s) r = 1; pthread_mutex_unlock(&g_mu); return r; }

static void *w_gbm_surface_create(void *dev, uint32_t w, uint32_t h, uint32_t fmt, uint32_t flags)
{
    int sw = swapped_size(&w, &h);
    void *s = ((void *(*)(void *, uint32_t, uint32_t, uint32_t, uint32_t))r_gbm_surface_create)(dev, w, h, fmt, flags);
    if (sw && s) { note_gbm(s); LOG("scanout surface %ux%u (the program asked for it landscape)", w, h); }
    return s;
}
static void *w_gbm_surface_create_with_modifiers(void *dev, uint32_t w, uint32_t h, uint32_t fmt, const uint64_t *mods, unsigned cnt)
{
    int sw = swapped_size(&w, &h);
    void *s = ((void *(*)(void *, uint32_t, uint32_t, uint32_t, const uint64_t *, unsigned))r_gbm_surface_create_with_modifiers)(dev, w, h, fmt, mods, cnt);
    if (sw && s) { note_gbm(s); LOG("scanout surface %ux%u (with modifiers)", w, h); }
    return s;
}
static void *w_gbm_surface_create_with_modifiers2(void *dev, uint32_t w, uint32_t h, uint32_t fmt, const uint64_t *mods, unsigned cnt, uint32_t flags)
{
    int sw = swapped_size(&w, &h);
    void *s = ((void *(*)(void *, uint32_t, uint32_t, uint32_t, const uint64_t *, unsigned, uint32_t))r_gbm_surface_create_with_modifiers2)(dev, w, h, fmt, mods, cnt, flags);
    if (sw && s) { note_gbm(s); LOG("scanout surface %ux%u (with modifiers2)", w, h); }
    return s;
}
static EGLSurface w_eglCreateWindowSurface(EGLDisplay d, EGLConfig c, void *win, const EGLint *a)
{
    EGLSurface s = ((EGLSurface (*)(EGLDisplay, EGLConfig, void *, const EGLint *))r_eglCreateWindowSurface)(d, c, win, a);
    if (s && is_gbm(win)) note_egl(s);
    return s;
}
static EGLSurface w_eglCreatePlatformWindowSurface(EGLDisplay d, EGLConfig c, void *win, const intptr_t *a)
{
    EGLSurface s = ((EGLSurface (*)(EGLDisplay, EGLConfig, void *, const intptr_t *))r_eglCreatePlatformWindowSurface)(d, c, win, a);
    if (s && is_gbm(win)) note_egl(s);
    return s;
}
static EGLSurface w_eglCreatePlatformWindowSurfaceEXT(EGLDisplay d, EGLConfig c, void *win, const EGLint *a)
{
    EGLSurface s = ((EGLSurface (*)(EGLDisplay, EGLConfig, void *, const EGLint *))r_eglCreatePlatformWindowSurfaceEXT)(d, c, win, a);
    if (s && is_gbm(win)) note_egl(s);
    return s;
}
static EGLBoolean w_eglQuerySurface(EGLDisplay d, EGLSurface s, EGLint attr, EGLint *v)
{
    EGLBoolean r = ((EGLBoolean (*)(EGLDisplay, EGLSurface, EGLint, EGLint *))r_eglQuerySurface)(d, s, attr, v);
    if (r && v && is_ours(s)) {
        if (attr == EGL_WIDTH) *v = g_ph;
        else if (attr == EGL_HEIGHT) *v = g_pw;
    }
    return r;
}

/* ---- GLES: framebuffer 0 is ours while the portrait surface is current */
typedef struct { EGLContext ctx; GLuint fbo, tex, rb, prog, vao, vbo; GLint loc; } Res;
#define MAXC 8
static Res g_res[MAXC];
static __thread Res *t_cur;          /* this thread's context draws to our surface */
static __thread GLuint t_draw, t_read;   /* what the program believes is bound */

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = ((GLuint (*)(GLenum))gl("glCreateShader"))(type);
    ((void (*)(GLuint, GLsizei, const GLchar *const *, const GLint *))gl("glShaderSource"))(s, 1, &src, NULL);
    ((void (*)(GLuint))gl("glCompileShader"))(s);
    return s;
}
static Res *res_for(EGLContext ctx)
{
    for (int i = 0; i < MAXC; i++) if (g_res[i].ctx == ctx && g_res[i].fbo) return &g_res[i];
    Res *r = NULL;
    for (int i = 0; i < MAXC; i++) if (!g_res[i].ctx) { r = &g_res[i]; break; }
    if (!r) return NULL;
    r->ctx = ctx;
    GLint W = g_ph, H = g_pw;   /* landscape */
    ((void (*)(GLsizei, GLuint *))gl("glGenTextures"))(1, &r->tex);
    ((void (*)(GLenum, GLuint))gl("glBindTexture"))(GL_TEXTURE_2D, r->tex);
    ((void (*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *))gl("glTexImage2D"))(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    void (*texi)(GLenum, GLenum, GLint) = gl("glTexParameteri");
    texi(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); texi(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    texi(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); texi(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    ((void (*)(GLsizei, GLuint *))gl("glGenRenderbuffers"))(1, &r->rb);
    ((void (*)(GLenum, GLuint))gl("glBindRenderbuffer"))(GL_RENDERBUFFER, r->rb);
    ((void (*)(GLenum, GLenum, GLsizei, GLsizei))gl("glRenderbufferStorage"))(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, W, H);
    ((void (*)(GLsizei, GLuint *))gl("glGenFramebuffers"))(1, &r->fbo);
    ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(GL_FRAMEBUFFER, r->fbo);
    ((void (*)(GLenum, GLenum, GLenum, GLuint, GLint))gl("glFramebufferTexture2D"))(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->tex, 0);
    ((void (*)(GLenum, GLenum, GLenum, GLuint))gl("glFramebufferRenderbuffer"))(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, r->rb);
    /* the quad that draws it rotated: portrait corner (x, y) in 0..1 reads landscape (u, v) */
    float q[16];
    static const float corner[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
    for (int i = 0; i < 4; i++) {
        float x = corner[i][0], y = corner[i][1], u, v;
        if (g_dir == 90) { u = y; v = 1 - x; } else { u = 1 - y; v = x; }
        q[i * 4 + 0] = x * 2 - 1; q[i * 4 + 1] = y * 2 - 1; q[i * 4 + 2] = u; q[i * 4 + 3] = v;
    }
    ((void (*)(GLsizei, GLuint *))gl("glGenVertexArrays"))(1, &r->vao);
    ((void (*)(GLuint))gl("glBindVertexArray"))(r->vao);
    ((void (*)(GLsizei, GLuint *))gl("glGenBuffers"))(1, &r->vbo);
    ((void (*)(GLenum, GLuint))gl("glBindBuffer"))(GL_ARRAY_BUFFER, r->vbo);
    ((void (*)(GLenum, GLsizeiptr, const void *, GLenum))gl("glBufferData"))(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
    void (*vap)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *) = gl("glVertexAttribPointer");
    void (*eva)(GLuint) = gl("glEnableVertexAttribArray");
    vap(0, 2, GL_FLOAT, 0, 16, (void *)0); eva(0);
    vap(1, 2, GL_FLOAT, 0, 16, (void *)8); eva(1);
    ((void (*)(GLuint))gl("glBindVertexArray"))(0);
    GLuint vs = compile(GL_VERTEX_SHADER, "attribute vec2 p; attribute vec2 uv; varying vec2 t; void main() { t = uv; gl_Position = vec4(p, 0.0, 1.0); }");
    GLuint fs = compile(GL_FRAGMENT_SHADER, "precision mediump float; varying vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }");
    r->prog = ((GLuint (*)(void))gl("glCreateProgram"))();
    ((void (*)(GLuint, GLuint))gl("glAttachShader"))(r->prog, vs);
    ((void (*)(GLuint, GLuint))gl("glAttachShader"))(r->prog, fs);
    ((void (*)(GLuint, GLuint, const GLchar *))gl("glBindAttribLocation"))(r->prog, 0, "p");
    ((void (*)(GLuint, GLuint, const GLchar *))gl("glBindAttribLocation"))(r->prog, 1, "uv");
    ((void (*)(GLuint))gl("glLinkProgram"))(r->prog);
    GLint ok = 0; ((void (*)(GLuint, GLenum, GLint *))gl("glGetProgramiv"))(r->prog, GL_LINK_STATUS, &ok);
    r->loc = ((GLint (*)(GLuint, const GLchar *))gl("glGetUniformLocation"))(r->prog, "s");
    LOG("context %p: offscreen %dx%d framebuffer %u, rotation %d, program %s", ctx, W, H, r->fbo, g_dir, ok ? "ok" : "FAILED");
    return r;
}

static EGLBoolean w_eglMakeCurrent(EGLDisplay d, EGLSurface draw, EGLSurface read, EGLContext ctx)
{
    EGLBoolean r = ((EGLBoolean (*)(EGLDisplay, EGLSurface, EGLSurface, EGLContext))r_eglMakeCurrent)(d, draw, read, ctx);
    t_cur = NULL;
    if (r && ctx && is_ours(draw)) {
        if (!r_glBindFramebuffer) r_glBindFramebuffer = gl("glBindFramebuffer");
        if (!r_glGetIntegerv) r_glGetIntegerv = gl("glGetIntegerv");
        if (!r_glBindFramebuffer || !r_glGetIntegerv) return r;
        pthread_mutex_lock(&g_mu);
        Res *res = res_for(ctx);
        pthread_mutex_unlock(&g_mu);
        if (res) {
            t_cur = res;
            ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(GL_FRAMEBUFFER, res->fbo);
            t_draw = t_read = 0;
        }
    }
    return r;
}

static void w_glBindFramebuffer(GLenum target, GLuint fb)
{
    if (t_cur) {
        if (target == GL_FRAMEBUFFER || target == GL_DRAW_FRAMEBUFFER) t_draw = fb;
        if (target == GL_FRAMEBUFFER || target == GL_READ_FRAMEBUFFER) t_read = fb;
        if (fb == 0) fb = t_cur->fbo;
    }
    ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(target, fb);
}
static void w_glGetIntegerv(GLenum p, GLint *v)
{
    ((void (*)(GLenum, GLint *))r_glGetIntegerv)(p, v);
    if (t_cur && v && (p == GL_FRAMEBUFFER_BINDING || p == GL_READ_FRAMEBUFFER_BINDING) && (GLuint)*v == t_cur->fbo) *v = 0;
}
/* WiiCompiled also links these GLES entry points directly. */
void glBindFramebuffer(GLenum target, GLuint fb)
{
    init_real();
    if (!r_glBindFramebuffer)
        r_glBindFramebuffer = real_dlsym(RTLD_NEXT, "glBindFramebuffer");
    w_glBindFramebuffer(target, fb);
}

void glGetIntegerv(GLenum pname, GLint *value)
{
    init_real();
    if (!r_glGetIntegerv)
        r_glGetIntegerv = real_dlsym(RTLD_NEXT, "glGetIntegerv");
    w_glGetIntegerv(pname, value);
}

static int default_target(GLenum target)
{
    return t_cur && ((target == GL_READ_FRAMEBUFFER) ? t_read == 0 : t_draw == 0);
}
static const GLenum *attach_fix(GLenum target, GLsizei n, const GLenum *a, GLenum *buf)
{
    if (!default_target(target) || n > 8) return a;
    for (int i = 0; i < n; i++)
        buf[i] = a[i] == GL_COLOR ? GL_COLOR_ATTACHMENT0 : a[i] == GL_DEPTH ? GL_DEPTH_ATTACHMENT : a[i] == GL_STENCIL ? GL_STENCIL_ATTACHMENT : a[i];
    return buf;
}
static void w_glInvalidateFramebuffer(GLenum target, GLsizei n, const GLenum *a)
{
    GLenum b[8];
    ((void (*)(GLenum, GLsizei, const GLenum *))r_glInvalidateFramebuffer)(target, n, attach_fix(target, n, a, b));
}
static void w_glDiscardFramebufferEXT(GLenum target, GLsizei n, const GLenum *a)
{
    GLenum b[8];
    ((void (*)(GLenum, GLsizei, const GLenum *))r_glDiscardFramebufferEXT)(target, n, attach_fix(target, n, a, b));
}
static void w_glDrawBuffers(GLsizei n, const GLenum *bufs)
{
    GLenum b[8];
    if (t_cur && t_draw == 0 && n <= 8) {
        for (int i = 0; i < n; i++) b[i] = bufs[i] == GL_BACK ? GL_COLOR_ATTACHMENT0 : bufs[i];
        bufs = b;
    }
    ((void (*)(GLsizei, const GLenum *))r_glDrawBuffers)(n, bufs);
}
static void w_glReadBuffer(GLenum src)
{
    if (t_cur && t_read == 0 && src == GL_BACK) src = GL_COLOR_ATTACHMENT0;
    ((void (*)(GLenum))r_glReadBuffer)(src);
}

/* draw our framebuffer rotated onto the real one, leaving the program's state as it was */
static void present_rotated(void)
{
    Res *r = t_cur;
    static void (*getiv)(GLenum, GLint *); static void (*getbv)(GLenum, GLboolean *);
    static GLboolean (*isen)(GLenum); static void (*en)(GLenum), (*dis)(GLenum);
    static void (*vp)(GLint, GLint, GLsizei, GLsizei); static void (*useprog)(GLuint);
    static void (*acttex)(GLenum); static void (*bindtex)(GLenum, GLuint); static void (*bindsamp)(GLuint, GLuint);
    static void (*bindvao)(GLuint); static void (*bindbuf)(GLenum, GLuint); static void (*cmask)(GLboolean, GLboolean, GLboolean, GLboolean);
    static void (*uni1i)(GLint, GLint); static void (*draw)(GLenum, GLint, GLsizei);
    if (!getiv) {
        getiv = r_glGetIntegerv; getbv = gl("glGetBooleanv"); isen = gl("glIsEnabled"); en = gl("glEnable"); dis = gl("glDisable");
        vp = gl("glViewport"); useprog = gl("glUseProgram"); acttex = gl("glActiveTexture"); bindtex = gl("glBindTexture");
        bindsamp = gl("glBindSampler"); bindvao = gl("glBindVertexArray"); bindbuf = gl("glBindBuffer"); cmask = gl("glColorMask");
        uni1i = gl("glUniform1i"); draw = gl("glDrawArrays");
    }
    GLint dfb, rfb, view[4], prog, atex, tex0, samp0, vao, abuf; GLboolean mask[4];
    static const GLenum caps[] = { GL_SCISSOR_TEST, GL_BLEND, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_DITHER,
                                   GL_RASTERIZER_DISCARD, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_POLYGON_OFFSET_FILL };
    GLboolean capv[sizeof caps / sizeof caps[0]];
    getiv(GL_FRAMEBUFFER_BINDING, &dfb); getiv(GL_READ_FRAMEBUFFER_BINDING, &rfb); getiv(GL_VIEWPORT, view);
    getiv(GL_CURRENT_PROGRAM, &prog); getiv(GL_ACTIVE_TEXTURE, &atex);
    acttex(GL_TEXTURE0); getiv(GL_TEXTURE_BINDING_2D, &tex0); getiv(GL_SAMPLER_BINDING, &samp0);
    getiv(GL_VERTEX_ARRAY_BINDING, &vao); getiv(GL_ARRAY_BUFFER_BINDING, &abuf); getbv(GL_COLOR_WRITEMASK, mask);
    for (unsigned i = 0; i < sizeof caps / sizeof caps[0]; i++) { capv[i] = isen(caps[i]); dis(caps[i]); }

    ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(GL_FRAMEBUFFER, 0);
    vp(0, 0, g_pw, g_ph);
    cmask(1, 1, 1, 1);
    useprog(r->prog); uni1i(r->loc, 0);
    bindtex(GL_TEXTURE_2D, r->tex); bindsamp(0, 0);
    bindvao(r->vao);
    draw(GL_TRIANGLE_STRIP, 0, 4);

    bindvao(vao); bindbuf(GL_ARRAY_BUFFER, abuf);
    bindsamp(0, samp0); bindtex(GL_TEXTURE_2D, tex0); acttex(atex);
    useprog(prog); cmask(mask[0], mask[1], mask[2], mask[3]);
    for (unsigned i = 0; i < sizeof caps / sizeof caps[0]; i++) if (capv[i]) en(caps[i]);
    vp(view[0], view[1], view[2], view[3]);
    /* back to what was bound (our framebuffer stands for 0) after the swap */
    t_draw = (GLuint)dfb == r->fbo ? 0 : dfb; t_read = (GLuint)rfb == r->fbo ? 0 : rfb;
}
static void rebind_after_swap(void)
{
    Res *r = t_cur;
    ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(GL_DRAW_FRAMEBUFFER, t_draw ? t_draw : r->fbo);
    ((void (*)(GLenum, GLuint))r_glBindFramebuffer)(GL_READ_FRAMEBUFFER, t_read ? t_read : r->fbo);
}
static EGLBoolean w_eglSwapBuffers(EGLDisplay d, EGLSurface s)
{
    if (!t_cur || !is_ours(s)) return ((EGLBoolean (*)(EGLDisplay, EGLSurface))r_eglSwapBuffers)(d, s);
    present_rotated();
    EGLBoolean r = ((EGLBoolean (*)(EGLDisplay, EGLSurface))r_eglSwapBuffers)(d, s);
    static _Thread_local int logged;
    if (r && !logged) {
        LOG("first rotated EGL swap (%d degrees)", g_dir);
        logged = 1;
    }
    rebind_after_swap();
    return r;
}
static EGLBoolean w_eglSwapBuffersWithDamageKHR(EGLDisplay d, EGLSurface s, const EGLint *rects, EGLint n)
{
    if (!t_cur || !is_ours(s)) return ((EGLBoolean (*)(EGLDisplay, EGLSurface, const EGLint *, EGLint))r_eglSwapBuffersWithDamageKHR)(d, s, rects, n);
    present_rotated();
    EGLBoolean r = ((EGLBoolean (*)(EGLDisplay, EGLSurface, const EGLint *, EGLint))r_eglSwapBuffersWithDamageKHR)(d, s, NULL, 0);
    rebind_after_swap();
    return r;
}
static EGLBoolean w_eglSwapBuffersWithDamageEXT(EGLDisplay d, EGLSurface s, const EGLint *rects, EGLint n)
{
    if (!t_cur || !is_ours(s)) return ((EGLBoolean (*)(EGLDisplay, EGLSurface, const EGLint *, EGLint))r_eglSwapBuffersWithDamageEXT)(d, s, rects, n);
    present_rotated();
    EGLBoolean r = ((EGLBoolean (*)(EGLDisplay, EGLSurface, const EGLint *, EGLint))r_eglSwapBuffersWithDamageEXT)(d, s, NULL, 0);
    rebind_after_swap();
    return r;
}

/* ---- RG52ROT_TRACE=1: counts of the buffer / framebuffer calls (to find what is not given back) */
REAL(gbm_surface_lock_front_buffer); REAL(gbm_surface_release_buffer); REAL(gbm_surface_has_free_buffers);
REAL(drmModeAddFB); REAL(drmModeAddFB2); REAL(drmModeAddFB2WithModifiers); REAL(drmModeRmFB); REAL(drmModePageFlip);
REAL(gbm_bo_create); REAL(gbm_bo_destroy); REAL(drmModeAtomicCommit);
static long c_lock, c_rel, c_addfb, c_rmfb, c_flip, c_flipfail, c_bocreate, c_bodestroy, c_free0, c_atomic;
static void trace_report(void)
{
    if (c_lock % 100 == 0)
        LOG("trace: lock %ld release %ld | addfb %ld rmfb %ld | flip %ld (failed %ld) atomic %ld setcrtc %ld | bo create %ld destroy %ld | no free buffers %ld",
            c_lock, c_rel, c_addfb, c_rmfb, c_flip, c_flipfail, c_atomic, c_setcrtc, c_bocreate, c_bodestroy, c_free0);
}
static void *w_gbm_surface_lock_front_buffer(void *s) { c_lock++; trace_report(); return ((void *(*)(void *))r_gbm_surface_lock_front_buffer)(s); }
static void w_gbm_surface_release_buffer(void *s, void *bo) { c_rel++; ((void (*)(void *, void *))r_gbm_surface_release_buffer)(s, bo); }
static int w_gbm_surface_has_free_buffers(void *s) { int r = ((int (*)(void *))r_gbm_surface_has_free_buffers)(s); if (!r) c_free0++; return r; }
static int w_drmModeAddFB(int fd, uint32_t w, uint32_t h, uint8_t d, uint8_t b, uint32_t pitch, uint32_t bo, uint32_t *id)
{ c_addfb++; if (c_addfb <= 4) LOG("trace: AddFB %ux%u pitch %u", w, h, pitch); return ((int (*)(int, uint32_t, uint32_t, uint8_t, uint8_t, uint32_t, uint32_t, uint32_t *))r_drmModeAddFB)(fd, w, h, d, b, pitch, bo, id); }
static int w_drmModeAddFB2(int fd, uint32_t w, uint32_t h, uint32_t f, const uint32_t hd[4], const uint32_t pt[4], const uint32_t of[4], uint32_t *id, uint32_t fl)
{ c_addfb++; if (c_addfb <= 4) LOG("trace: AddFB2 %ux%u pitch %u", w, h, pt[0]); return ((int (*)(int, uint32_t, uint32_t, uint32_t, const uint32_t *, const uint32_t *, const uint32_t *, uint32_t *, uint32_t))r_drmModeAddFB2)(fd, w, h, f, hd, pt, of, id, fl); }
static int w_drmModeAddFB2WithModifiers(int fd, uint32_t w, uint32_t h, uint32_t f, const uint32_t hd[4], const uint32_t pt[4], const uint32_t of[4], const uint64_t mo[4], uint32_t *id, uint32_t fl)
{ c_addfb++; if (c_addfb <= 4) LOG("trace: AddFB2WithModifiers %ux%u", w, h); return ((int (*)(int, uint32_t, uint32_t, uint32_t, const uint32_t *, const uint32_t *, const uint32_t *, const uint64_t *, uint32_t *, uint32_t))r_drmModeAddFB2WithModifiers)(fd, w, h, f, hd, pt, of, mo, id, fl); }
static int w_drmModeRmFB(int fd, uint32_t id) { c_rmfb++; return ((int (*)(int, uint32_t))r_drmModeRmFB)(fd, id); }
static int w_drmModePageFlip(int fd, uint32_t crtc, uint32_t fb, uint32_t fl, void *ud)
{ int r = ((int (*)(int, uint32_t, uint32_t, uint32_t, void *))r_drmModePageFlip)(fd, crtc, fb, fl, ud); c_flip++; if (r) { c_flipfail++; if (c_flipfail <= 3) LOG("trace: PageFlip -> %d", r); } return r; }
static void *w_gbm_bo_create(void *d, uint32_t w, uint32_t h, uint32_t f, uint32_t fl) { c_bocreate++; return ((void *(*)(void *, uint32_t, uint32_t, uint32_t, uint32_t))r_gbm_bo_create)(d, w, h, f, fl); }
static void w_gbm_bo_destroy(void *bo) { c_bodestroy++; ((void (*)(void *))r_gbm_bo_destroy)(bo); }
static int w_drmModeAtomicCommit(int fd, void *req, uint32_t fl, void *ud) { c_atomic++; return ((int (*)(int, void *, uint32_t, void *))r_drmModeAtomicCommit)(fd, req, fl, ud); }

/* ---- the lookups */
static void *w_eglGetProcAddress(const char *name);
#define HOOK(name) if (!strcmp(n, #name)) { if (p != (void *)w_##name) r_##name = p; return (void *)w_##name; }
static void *wrap(const char *n, void *p)
{
    if (!p || !g_on || !n) return p;
    HOOK(drmModeGetConnector) HOOK(drmModeGetConnectorCurrent) HOOK(drmModeGetCrtc) HOOK(drmModeSetCrtc) HOOK(drmSetClientCap)
    HOOK(gbm_surface_create) HOOK(gbm_surface_create_with_modifiers) HOOK(gbm_surface_create_with_modifiers2)
    if (g_trace) {
        HOOK(gbm_surface_lock_front_buffer) HOOK(gbm_surface_release_buffer) HOOK(gbm_surface_has_free_buffers)
        HOOK(drmModeAddFB) HOOK(drmModeAddFB2) HOOK(drmModeAddFB2WithModifiers) HOOK(drmModeRmFB) HOOK(drmModePageFlip)
        HOOK(gbm_bo_create) HOOK(gbm_bo_destroy) HOOK(drmModeAtomicCommit)
    }
    if (!g_glon && (!strncmp(n, "gl", 2) || !strncmp(n, "egl", 3))) return p;   /* RG52ROT_GL=0: only the DRM/GBM part */
    HOOK(eglCreateWindowSurface) HOOK(eglCreatePlatformWindowSurface) HOOK(eglCreatePlatformWindowSurfaceEXT)
    HOOK(eglQuerySurface) HOOK(eglMakeCurrent) HOOK(eglSwapBuffers) HOOK(eglSwapBuffersWithDamageKHR)
    HOOK(eglSwapBuffersWithDamageEXT)
    if (p == (void *)glBindFramebuffer || p == (void *)glGetIntegerv) return p;
    HOOK(glBindFramebuffer) HOOK(glGetIntegerv) HOOK(glInvalidateFramebuffer) HOOK(glDiscardFramebufferEXT)
    HOOK(glDrawBuffers) HOOK(glReadBuffer)
    if (!strcmp(n, "eglGetProcAddress")) { if (p != (void *)w_eglGetProcAddress) real_egpa = p; return (void *)w_eglGetProcAddress; }
    return p;
}
static void *w_eglGetProcAddress(const char *name) { return wrap(name, real_egpa ? real_egpa(name) : NULL); }

void *dlsym(void *h, const char *name)
{
    init_real();
    void *p = real_dlsym(h, name);
    if (g_trace && name && (!strncmp(name, "gbm", 3) || !strncmp(name, "drm", 3) || !strncmp(name, "egl", 3))) LOG("dlsym %s -> %p", name, p);
    if (h != RTLD_DEFAULT && h != RTLD_NEXT && name && name[0] == 'g' && name[1] == 'l' && name[2] >= 'A' && name[2] <= 'Z' && p) g_gles = h;
    return wrap(name, p);
}
