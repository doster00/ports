// The game creates its own EGL display, surface and context through dlopen("libEGL.so"),
// which gmloader-next's dlopen/dlsym route to the tables in so_dynamic_libraries. This table
// comes first there and answers the calls that touch the window with SDL's display, surface
// and context (created in main.cpp, made current on whatever thread the game renders from).
// Everything else falls through to gmloader-next's EGL thunks (the real Mali libEGL).
#include <SDL2/SDL.h>
#include <EGL/egl.h>
#include <stdint.h>
#include <string.h>

#include "platform.h"
#include "so_util.h"
#include "wd.h"

static EGLDisplay g_dpy = EGL_NO_DISPLAY;
static EGLSurface g_surf = EGL_NO_SURFACE;
static EGLContext g_ctx = EGL_NO_CONTEXT;
static EGLConfig g_cfg = nullptr;

#define FAKE_SURFACE ((EGLSurface)(uintptr_t)0x57445346) /* 'WDSF' */
#define FAKE_CONTEXT ((EGLContext)(uintptr_t)0x57444358) /* 'WDCX' */

typedef EGLDisplay (*pGetCurrentDisplay)(void);
typedef EGLSurface (*pGetCurrentSurface)(EGLint);
typedef EGLContext (*pGetCurrentContext)(void);
typedef EGLBoolean (*pGetConfigAttrib)(EGLDisplay, EGLConfig, EGLint, EGLint *);
typedef EGLBoolean (*pQueryContext)(EGLDisplay, EGLContext, EGLint, EGLint *);
typedef EGLBoolean (*pChooseConfig)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
static pGetConfigAttrib real_GetConfigAttrib;

// Called by main.cpp while SDL's context is current on the main thread, before the game starts.
void wd_egl_capture(void)
{
    auto cd = (pGetCurrentDisplay)SDL_GL_GetProcAddress("eglGetCurrentDisplay");
    auto cs = (pGetCurrentSurface)SDL_GL_GetProcAddress("eglGetCurrentSurface");
    auto cc = (pGetCurrentContext)SDL_GL_GetProcAddress("eglGetCurrentContext");
    auto qc = (pQueryContext)SDL_GL_GetProcAddress("eglQueryContext");
    auto ch = (pChooseConfig)SDL_GL_GetProcAddress("eglChooseConfig");
    real_GetConfigAttrib = (pGetConfigAttrib)SDL_GL_GetProcAddress("eglGetConfigAttrib");
    g_dpy = cd ? cd() : EGL_NO_DISPLAY;
    g_surf = cs ? cs(EGL_DRAW) : EGL_NO_SURFACE;
    g_ctx = cc ? cc() : EGL_NO_CONTEXT;
    // the config SDL used, so eglGetConfigAttrib answers about the real one
    EGLint id = 0, n = 0;
    if (qc && qc(g_dpy, g_ctx, EGL_CONFIG_ID, &id) && ch) {
        EGLint attr[] = { EGL_CONFIG_ID, id, EGL_NONE };
        ch(g_dpy, attr, &g_cfg, 1, &n);
    }
    WD_LOG("EGL: SDL display %p surface %p context %p config id %d", g_dpy, g_surf, g_ctx, id);
}

// first few calls of each bridged function go to the log, to see how far the game's EGL setup gets
#define TRACE(name) do { static int n_; if (n_ < 3) { n_++; WD_LOG("EGL call: %s", name); } } while (0)

static ABI_ATTR EGLDisplay b_eglGetDisplay(EGLNativeDisplayType) { TRACE("eglGetDisplay"); return g_dpy; }
static ABI_ATTR EGLDisplay b_eglGetPlatformDisplay(EGLenum, void *, const intptr_t *) { TRACE("eglGetPlatformDisplay"); return g_dpy; }
static ABI_ATTR EGLBoolean b_eglInitialize(EGLDisplay, EGLint *maj, EGLint *min) { TRACE("eglInitialize"); if (maj) *maj = 1; if (min) *min = 4; return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglTerminate(EGLDisplay) { return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglBindAPI(EGLenum) { return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglChooseConfig(EGLDisplay, const EGLint *, EGLConfig *configs, EGLint size, EGLint *num)
{
    TRACE("eglChooseConfig");
    if (configs && size > 0) configs[0] = g_cfg;
    if (num) *num = 1;
    return EGL_TRUE;
}
static ABI_ATTR EGLBoolean b_eglGetConfigAttrib(EGLDisplay d, EGLConfig, EGLint attr, EGLint *v)
{
    return real_GetConfigAttrib ? real_GetConfigAttrib(g_dpy, g_cfg, attr, v) : EGL_FALSE;
}
static ABI_ATTR EGLSurface b_eglCreateWindowSurface(EGLDisplay, EGLConfig, EGLNativeWindowType, const EGLint *) { TRACE("eglCreateWindowSurface"); return FAKE_SURFACE; }
static ABI_ATTR EGLContext b_eglCreateContext(EGLDisplay, EGLConfig, EGLContext, const EGLint *attr)
{
    TRACE("eglCreateContext");
    for (const EGLint *a = attr; a && *a != EGL_NONE; a += 2)
        if (a[0] == 0x3098 /* EGL_CONTEXT_CLIENT_VERSION */) WD_LOG("EGL: game asks for a GLES %d context", a[1]);
    return FAKE_CONTEXT;
}
static ABI_ATTR EGLBoolean b_eglDestroySurface(EGLDisplay, EGLSurface) { return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglDestroyContext(EGLDisplay, EGLContext) { return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglMakeCurrent(EGLDisplay, EGLSurface draw, EGLSurface, EGLContext ctx)
{
    TRACE("eglMakeCurrent");
    int r = (ctx == EGL_NO_CONTEXT || draw == EGL_NO_SURFACE) ? SDL_GL_MakeCurrent(wd_window(), NULL)
                                                               : SDL_GL_MakeCurrent(wd_window(), wd_glcontext());
    if (r != 0) WD_LOG("EGL: SDL_GL_MakeCurrent failed: %s", SDL_GetError());
    return r == 0 ? EGL_TRUE : EGL_FALSE;
}
static ABI_ATTR EGLBoolean b_eglSwapBuffers(EGLDisplay, EGLSurface) { TRACE("eglSwapBuffers"); SDL_GL_SwapWindow(wd_window()); wd_frame_done(); return EGL_TRUE; }
static ABI_ATTR EGLBoolean b_eglSwapInterval(EGLDisplay, EGLint n) { return SDL_GL_SetSwapInterval(n) == 0; }
static ABI_ATTR EGLBoolean b_eglQuerySurface(EGLDisplay, EGLSurface, EGLint attr, EGLint *v)
{
    int w, h; wd_drawable_size(&w, &h);
    if (attr == EGL_WIDTH) { *v = w; return EGL_TRUE; }
    if (attr == EGL_HEIGHT) { *v = h; return EGL_TRUE; }
    return EGL_FALSE;
}
static ABI_ATTR EGLSurface b_eglGetCurrentSurface(EGLint) { return SDL_GL_GetCurrentContext() ? FAKE_SURFACE : EGL_NO_SURFACE; }
static ABI_ATTR EGLContext b_eglGetCurrentContext(void) { return SDL_GL_GetCurrentContext() ? FAKE_CONTEXT : EGL_NO_CONTEXT; }
static ABI_ATTR EGLDisplay b_eglGetCurrentDisplay(void) { return g_dpy; }

// The loader exports EGL wrappers of its own under the same names (for the Switch game) and gets
// the real ones through dlsym(libEGL, "eglGetProcAddress"). Without this entry that lookup fell
// through to the loader's own export, whose call_once ran into itself (deadlock, 08/11/2026).
extern DynLibFunction symtable_wd_egl[];
static ABI_ATTR void *b_eglGetProcAddress(const char *name)
{
    TRACE("eglGetProcAddress");
    for (DynLibFunction *f = symtable_wd_egl; f->symbol; f++)
        if (!strcmp(f->symbol, name)) return (void *)f->func;
    void *p = SDL_GL_GetProcAddress(name);
    if (!p) WD_LOG("eglGetProcAddress(%s) -> NULL", name);
    return p;
}

#define B(name) { #name, (uintptr_t)&b_##name }
DynLibFunction symtable_wd_egl[] = {
    B(eglGetDisplay), B(eglGetPlatformDisplay), B(eglInitialize), B(eglTerminate), B(eglBindAPI),
    B(eglChooseConfig), B(eglGetConfigAttrib), B(eglCreateWindowSurface), B(eglCreateContext),
    B(eglDestroySurface), B(eglDestroyContext), B(eglMakeCurrent), B(eglSwapBuffers),
    B(eglSwapInterval), B(eglQuerySurface), B(eglGetCurrentSurface), B(eglGetCurrentContext),
    B(eglGetCurrentDisplay), B(eglGetProcAddress),
    { NULL, 0 }
};
