#!/usr/bin/env python3
"""TL1 rotate: painel em retrato (RG52 Mini 720x1280) com o jogo em paisagem.

Aplica (idempotente) na árvore da OGRE 14.6:
  - GLES2/src/glesw.c: com TL1_ROTATE=90|270, o "framebuffer 0" vira um FBO 1280x720 nosso
    (glBindFramebuffer/glGetIntegerv/Invalidate/Discard/DrawBuffers/ReadBuffer embrulhados no glesw)
    e tl1rot_present() desenha esse FBO girado no framebuffer real antes da troca.
  - EGLWindow (currentGLContext/kmsdrm): tamanho informado em paisagem; giro antes do SDL_GL_SwapWindow.
  - X11EGLWindow::resize: tamanho em retrato vindo do SDL é virado.
Sem TL1_ROTATE nada é instalado (caminho do RG43H igual). TL1_ROTATE_FORCE=1 gira mesmo em painel
paisagem (só para testar a mecânica por captura).
Técnica do rg52rot.so (D:/Projetos/ports/rg52rot, cópia corrigida em nsmbw-recomp), aqui dentro do binário.
Uso: python3 ogre_rot_edit.py ~/work/tl1-ogre/ogre
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1]) / "RenderSystems"
MARK = "TL1 rotate"

ROT_C = r'''
/* ---- TL1 rotate (painel retrato; ver scripts/ogre_rot_edit.py do port torchlight1) */
#include <stdlib.h>
#include <string.h>
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_SAMPLER_BINDING
#define GL_SAMPLER_BINDING 0x8919
#endif
#ifndef GL_VERTEX_ARRAY_BINDING
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#endif
static int tl1r_req, tl1r_dir = 270, tl1r_pw, tl1r_ph, tl1r_installed;
static GLuint tl1r_fbo, tl1r_tex, tl1r_rb, tl1r_prog, tl1r_vao, tl1r_vbo, tl1r_draw, tl1r_read;
static GLint tl1r_loc;
static PFNGLBINDFRAMEBUFFERPROC tl1r_bind; static PFNGLGETINTEGERVPROC tl1r_getiv;
static PFNGLINVALIDATEFRAMEBUFFERPROC tl1r_inval; static PFNGLDISCARDFRAMEBUFFEREXTPROC tl1r_disc;
static PFNGLDRAWBUFFERSPROC tl1r_dbufs; static PFNGLREADBUFFERPROC tl1r_rbuf;

static void GL_APIENTRY tl1r_w_bind(GLenum t, GLuint fb)
{
    if (t == GL_FRAMEBUFFER || t == GL_DRAW_FRAMEBUFFER) tl1r_draw = fb;
    if (t == GL_FRAMEBUFFER || t == GL_READ_FRAMEBUFFER) tl1r_read = fb;
    tl1r_bind(t, fb ? fb : tl1r_fbo);
}
static void GL_APIENTRY tl1r_w_getiv(GLenum p, GLint *v)
{
    tl1r_getiv(p, v);
    if (v && (p == GL_FRAMEBUFFER_BINDING || p == GL_READ_FRAMEBUFFER_BINDING) && (GLuint)*v == tl1r_fbo) *v = 0;
}
static const GLenum *tl1r_fix(GLenum t, GLsizei n, const GLenum *a, GLenum *b)
{
    int def = (t == GL_READ_FRAMEBUFFER) ? tl1r_read == 0 : tl1r_draw == 0;
    if (!def || n > 8) return a;
    for (int i = 0; i < n; i++)
        b[i] = a[i] == GL_COLOR ? GL_COLOR_ATTACHMENT0 : a[i] == GL_DEPTH ? GL_DEPTH_ATTACHMENT :
               a[i] == GL_STENCIL ? GL_STENCIL_ATTACHMENT : a[i];
    return b;
}
static void GL_APIENTRY tl1r_w_inval(GLenum t, GLsizei n, const GLenum *a) { GLenum b[8]; tl1r_inval(t, n, tl1r_fix(t, n, a, b)); }
static void GL_APIENTRY tl1r_w_disc(GLenum t, GLsizei n, const GLenum *a) { GLenum b[8]; tl1r_disc(t, n, tl1r_fix(t, n, a, b)); }
static void GL_APIENTRY tl1r_w_dbufs(GLsizei n, const GLenum *bufs)
{
    GLenum b[8];
    if (tl1r_draw == 0 && n <= 8) { for (int i = 0; i < n; i++) b[i] = bufs[i] == GL_BACK ? GL_COLOR_ATTACHMENT0 : bufs[i]; bufs = b; }
    tl1r_dbufs(n, bufs);
}
static void GL_APIENTRY tl1r_w_rbuf(GLenum s) { tl1r_rbuf(tl1r_read == 0 && s == GL_BACK ? GL_COLOR_ATTACHMENT0 : s); }

static GLuint tl1r_shader(GLenum type, const char *src)
{
    GLuint s = gleswCreateShader(type);
    gleswShaderSource(s, 1, &src, NULL);
    gleswCompileShader(s);
    return s;
}

/* chamado com o contexto corrente, depois do load_procs */
static void tl1rot_install(void)
{
    if (!tl1r_req || tl1r_installed || !gleswGenFramebuffers || !gleswBindFramebuffer) return;
    tl1r_installed = 1;
    GLint W = tl1r_ph, H = tl1r_pw;   /* paisagem */
    gleswGenTextures(1, &tl1r_tex);
    gleswBindTexture(GL_TEXTURE_2D, tl1r_tex);
    gleswTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    gleswTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gleswTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gleswTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gleswTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gleswBindTexture(GL_TEXTURE_2D, 0);
    gleswGenRenderbuffers(1, &tl1r_rb);
    gleswBindRenderbuffer(GL_RENDERBUFFER, tl1r_rb);
    gleswRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, W, H);
    gleswBindRenderbuffer(GL_RENDERBUFFER, 0);
    gleswGenFramebuffers(1, &tl1r_fbo);
    gleswBindFramebuffer(GL_FRAMEBUFFER, tl1r_fbo);
    gleswFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tl1r_tex, 0);
    gleswFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, tl1r_rb);
    GLenum st = gleswCheckFramebufferStatus(GL_FRAMEBUFFER);
    /* quadro girado: canto (x, y) do painel lê (u, v) da imagem paisagem */
    float q[16];
    static const float corner[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
    for (int i = 0; i < 4; i++) {
        float x = corner[i][0], y = corner[i][1], u, v;
        if (tl1r_dir == 90) { u = y; v = 1 - x; } else { u = 1 - y; v = x; }
        q[i * 4 + 0] = x * 2 - 1; q[i * 4 + 1] = y * 2 - 1; q[i * 4 + 2] = u; q[i * 4 + 3] = v;
    }
    gleswGenVertexArrays(1, &tl1r_vao);
    gleswBindVertexArray(tl1r_vao);
    gleswGenBuffers(1, &tl1r_vbo);
    gleswBindBuffer(GL_ARRAY_BUFFER, tl1r_vbo);
    gleswBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
    gleswVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void *)0); gleswEnableVertexAttribArray(0);
    gleswVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void *)8); gleswEnableVertexAttribArray(1);
    gleswBindVertexArray(0);
    gleswBindBuffer(GL_ARRAY_BUFFER, 0);
    GLuint vs = tl1r_shader(GL_VERTEX_SHADER, "attribute vec2 p; attribute vec2 uv; varying vec2 t; void main() { t = uv; gl_Position = vec4(p, 0.0, 1.0); }");
    GLuint fs = tl1r_shader(GL_FRAGMENT_SHADER, "precision mediump float; varying vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }");
    tl1r_prog = gleswCreateProgram();
    gleswAttachShader(tl1r_prog, vs); gleswAttachShader(tl1r_prog, fs);
    gleswBindAttribLocation(tl1r_prog, 0, "p"); gleswBindAttribLocation(tl1r_prog, 1, "uv");
    gleswLinkProgram(tl1r_prog);
    GLint ok = 0; gleswGetProgramiv(tl1r_prog, GL_LINK_STATUS, &ok);
    tl1r_loc = gleswGetUniformLocation(tl1r_prog, "s");
    /* embrulhos: a OGRE acha que o FBO nosso é o 0 */
    tl1r_bind = gleswBindFramebuffer; gleswBindFramebuffer = tl1r_w_bind;
    tl1r_getiv = gleswGetIntegerv; gleswGetIntegerv = tl1r_w_getiv;
    if (gleswInvalidateFramebuffer) { tl1r_inval = gleswInvalidateFramebuffer; gleswInvalidateFramebuffer = tl1r_w_inval; }
    if (gleswDiscardFramebufferEXT) { tl1r_disc = gleswDiscardFramebufferEXT; gleswDiscardFramebufferEXT = tl1r_w_disc; }
    if (gleswDrawBuffers) { tl1r_dbufs = gleswDrawBuffers; gleswDrawBuffers = tl1r_w_dbufs; }
    if (gleswReadBuffer) { tl1r_rbuf = gleswReadBuffer; gleswReadBuffer = tl1r_w_rbuf; }
    tl1r_draw = tl1r_read = 0;
    fprintf(stderr, "[tl1rot] painel %dx%d -> imagem %dx%d, giro %d, fbo %u (status 0x%x), programa %s\n",
            tl1r_pw, tl1r_ph, W, H, tl1r_dir, tl1r_fbo, st, ok ? "ok" : "FALHOU");
}

/* EGLWindow: superfície pw x ph. Devolve 1 se a imagem deve ser feita em paisagem (ph x pw). */
int tl1rot_request(int pw, int ph)
{
    const char *e = getenv("TL1_ROTATE");
    if (!e || (strcmp(e, "90") && strcmp(e, "270"))) return 0;
    const char *f = getenv("TL1_ROTATE_FORCE");
    if (ph <= pw && !(f && *f == '1')) return 0;
    tl1r_dir = atoi(e);
    tl1r_pw = pw; tl1r_ph = ph; tl1r_req = 1;
    tl1rot_install();   /* só se o glesw já estiver carregado */
    return 1;
}
int tl1rot_active(void) { return tl1r_req; }
/* resize vindo do SDL com o tamanho da superfície: vira para paisagem */
void tl1rot_fix_size(unsigned *w, unsigned *h)
{
    if (tl1r_req && *w == (unsigned)tl1r_pw && *h == (unsigned)tl1r_ph) { *w = tl1r_ph; *h = tl1r_pw; }
}

/* desenha o FBO girado no framebuffer real, devolvendo o estado como estava */
void tl1rot_present(void)
{
    if (!tl1r_fbo) return;
    GLint dfb, rfb, view[4], prog, atex, tex0, samp0 = 0, vao, abuf; GLboolean mask[4];
    static const GLenum caps[] = { GL_SCISSOR_TEST, GL_BLEND, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_DITHER,
                                   GL_RASTERIZER_DISCARD, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_POLYGON_OFFSET_FILL };
    GLboolean capv[sizeof caps / sizeof caps[0]];
    tl1r_getiv(GL_FRAMEBUFFER_BINDING, &dfb); tl1r_getiv(GL_READ_FRAMEBUFFER_BINDING, &rfb); tl1r_getiv(GL_VIEWPORT, view);
    tl1r_getiv(GL_CURRENT_PROGRAM, &prog); tl1r_getiv(GL_ACTIVE_TEXTURE, &atex);
    gleswActiveTexture(GL_TEXTURE0); tl1r_getiv(GL_TEXTURE_BINDING_2D, &tex0);
    if (gleswBindSampler) tl1r_getiv(GL_SAMPLER_BINDING, &samp0);
    tl1r_getiv(GL_VERTEX_ARRAY_BINDING, &vao); tl1r_getiv(GL_ARRAY_BUFFER_BINDING, &abuf); gleswGetBooleanv(GL_COLOR_WRITEMASK, mask);
    for (unsigned i = 0; i < sizeof caps / sizeof caps[0]; i++) { capv[i] = gleswIsEnabled(caps[i]); gleswDisable(caps[i]); }

    tl1r_bind(GL_FRAMEBUFFER, 0);
    gleswViewport(0, 0, tl1r_pw, tl1r_ph);
    gleswColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gleswUseProgram(tl1r_prog); gleswUniform1i(tl1r_loc, 0);
    gleswBindTexture(GL_TEXTURE_2D, tl1r_tex); if (gleswBindSampler) gleswBindSampler(0, 0);
    gleswBindVertexArray(tl1r_vao);
    gleswDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    gleswBindVertexArray(vao); gleswBindBuffer(GL_ARRAY_BUFFER, abuf);
    if (gleswBindSampler) gleswBindSampler(0, samp0);
    gleswBindTexture(GL_TEXTURE_2D, tex0); gleswActiveTexture(atex);
    gleswUseProgram(prog); gleswColorMask(mask[0], mask[1], mask[2], mask[3]);
    for (unsigned i = 0; i < sizeof caps / sizeof caps[0]; i++) if (capv[i]) gleswEnable(caps[i]);
    gleswViewport(view[0], view[1], view[2], view[3]);
    tl1r_draw = (GLuint)dfb == tl1r_fbo ? 0 : dfb; tl1r_read = (GLuint)rfb == tl1r_fbo ? 0 : rfb;
}
void tl1rot_after_swap(void)
{
    if (!tl1r_fbo) return;
    tl1r_bind(GL_DRAW_FRAMEBUFFER, tl1r_draw ? tl1r_draw : tl1r_fbo);
    tl1r_bind(GL_READ_FRAMEBUFFER, tl1r_read ? tl1r_read : tl1r_fbo);
}
/* ---- fim TL1 rotate */

'''

DECL = '''
// TL1 rotate (glesw.c do GLES2; fracos: sem o GLES2 nada muda)
extern "C" {
int tl1rot_request(int pw, int ph) __attribute__((weak));
int tl1rot_active(void) __attribute__((weak));
void tl1rot_present(void) __attribute__((weak));
void tl1rot_after_swap(void) __attribute__((weak));
void tl1rot_fix_size(unsigned* w, unsigned* h) __attribute__((weak));
}
'''


def edit(path, pairs):
    p = root / path
    s = p.read_text()
    if MARK in s:
        print("já aplicado:", path)
        return
    for old, new in pairs:
        if s.count(old) < 1:
            sys.exit(f"não achei em {path}: {old[:60]!r}")
        s = s.replace(old, new)
    p.write_text(s, newline="\n")
    print("ok:", path)


edit("GLES2/src/glesw.c", [
    ("static void load_procs(GLESWGetProcAddressProc proc);\n",
     "static void load_procs(GLESWGetProcAddressProc proc);\n" + ROT_C),
    ("\treturn parse_version();", "\ttl1rot_install(); /* TL1 rotate */\n\treturn parse_version();"),
])

edit("GLSupport/src/EGL/OgreEGLWindow.cpp", [
    ("namespace Ogre {", DECL + "\nnamespace Ogre {"),
    ("""            mExternalSwapFn(mExternalSwapArg); // TL1: SDL_GL_SwapWindow (page flip GBM)
            return;""",
     """            bool rot = tl1rot_active && tl1rot_active(); // TL1 rotate
            if (rot) tl1rot_present();
            mExternalSwapFn(mExternalSwapArg); // TL1: SDL_GL_SwapWindow (page flip GBM)
            if (rot) tl1rot_after_swap();
            return;"""),
    ("""                eglQuerySurface(mEglDisplay, mEglSurface, EGL_HEIGHT, &h);
""",
     """                eglQuerySurface(mEglDisplay, mEglSurface, EGL_HEIGHT, &h);
                if (tl1rot_request && tl1rot_request(w, h)) std::swap(w, h); // TL1 rotate: imagem em paisagem
"""),
])

edit("GLSupport/src/EGL/X11/OgreX11EGLWindow.cpp", [
    ("namespace Ogre {", DECL + "\nnamespace Ogre {"),
    ("""    void X11EGLWindow::resize(uint width, uint height)
    {
        if (mClosed)
        {
            return;
        }
""",
     """    void X11EGLWindow::resize(uint width, uint height)
    {
        if (mClosed)
        {
            return;
        }
        if (tl1rot_fix_size) tl1rot_fix_size(&width, &height); // TL1 rotate
"""),
])
