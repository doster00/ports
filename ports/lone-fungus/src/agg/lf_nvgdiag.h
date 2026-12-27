/* Diagnóstico dos textos (NanoVG): LF_NVGDIAG=<n> descreve os n primeiros desenhos do programa que tem "viewSize". */
#ifndef LF_NVGDIAG_H
#define LF_NVGDIAG_H
static int lf_nvg_soma(int w, int h, int *mx) {
    unsigned char *b = (unsigned char *)malloc((size_t)w * h * 4); int s = 0; *mx = 0; if (!b) return -1;
    memset(b, 0, (size_t)w * h * 4); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, b);
    for (int i = 0; i < w * h; i++) { if (b[4 * i + 3]) s++; if (b[4 * i] > *mx) *mx = b[4 * i]; }
    free(b); return s;
}
static void lf_nvg_draw(GLenum mode, GLint first, GLsizei n) {
    static int q = -1; static GLuint pv; if (q < 0) { const char *e = getenv("LF_NVGDIAG"); q = e ? atoi(e) : 0; }
    GLint pr = 0; if (q > 0) glGetIntegerv(GL_CURRENT_PROGRAM, &pr);
    if (q <= 0 || !pr || glGetUniformLocation((GLuint)pr, "viewSize") < 0) { agg_glDrawArrays(mode, first, n); return; }
    q--; (void)pv;
    void *(*map)(GLenum, GLintptr, GLsizeiptr, GLbitfield) = (void *(*)(GLenum, GLintptr, GLsizeiptr, GLbitfield))eglGetProcAddress("glMapBufferRange");
    GLboolean (*unmap)(GLenum) = (GLboolean (*)(GLenum))eglGetProcAddress("glUnmapBuffer");
    void (*geti)(GLenum, GLuint, GLint *) = (void (*)(GLenum, GLuint, GLint *))eglGetProcAddress("glGetIntegeri_v");
    GLint vp[4], sc[4], fb, tx, ub, abuf, cf, ff, a[8] = {0}; float vs[2] = {0}, cc[4]; int mx, m2;
    GLenum e0 = glGetError();
    glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_SCISSOR_BOX, sc); glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tx); glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &abuf);
    glGetIntegerv(GL_CULL_FACE_MODE, &cf); glGetIntegerv(GL_FRONT_FACE, &ff); geti(0x8A28, 0, &ub); (void)cc;
    lfb_GetUniformfv((GLuint)pr, glGetUniformLocation((GLuint)pr, "viewSize"), vs);
    glGetIntegerv(GL_COLOR_WRITEMASK, a);
    printf("LF_NVG prog=%d modo=%x n=%d fbo=%d status=%x vp=%d,%d,%d,%d sc=%d:%d,%d,%d,%d tex=%d ubo=%d view=%g,%g cull=%d/%x ff=%x sten=%d depth=%d blend=%d mask=%d%d%d%d err=%x\n", pr, mode, n, fb, glCheckFramebufferStatus(GL_FRAMEBUFFER), vp[0], vp[1], vp[2], vp[3],
        glIsEnabled(GL_SCISSOR_TEST), sc[0], sc[1], sc[2], sc[3], tx, ub, vs[0], vs[1], glIsEnabled(GL_CULL_FACE), cf, ff, glIsEnabled(GL_STENCIL_TEST), glIsEnabled(GL_DEPTH_TEST), glIsEnabled(GL_BLEND), a[0], a[1], a[2], a[3], e0);
    for (GLuint i = 0; i < 2; i++) { GLint en, sz, st, bf; lfb_GetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &en); lfb_GetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &sz); lfb_GetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &st); lfb_GetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &bf);
        void *pt; ((void (*)(GLuint, GLenum, void **))eglGetProcAddress("glGetVertexAttribPointerv"))(i, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pt); printf("LF_NVG attr%u on=%d size=%d stride=%d buf=%d off=%p\n", i, en, sz, st, bf, pt); }
    printf("LF_NVG loc vertex=%d tcoord=%d\n", glGetAttribLocation((GLuint)pr, "vertex"), glGetAttribLocation((GLuint)pr, "tcoord"));
    float *v = (float *)map(GL_ARRAY_BUFFER, 0, 96, 1); if (v) { for (int i = 0; i < 6; i++) printf(" v%d=%g,%g,%g,%g", i, v[4 * i], v[4 * i + 1], v[4 * i + 2], v[4 * i + 3]); putchar('\n'); unmap(GL_ARRAY_BUFFER); }
    float *u = (float *)map(0x8A11, 0, 176, 1); if (u) { for (int i = 0; i < 44; i++) if (i < 42) printf(" %g", u[i]); else printf(" i%d", ((int *)u)[i]); putchar('\n'); unmap(0x8A11); }
    if (glIsTexture((GLuint)tx)) { GLuint f; GLint s[4]; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, (GLuint)tx, 0);
        printf("LF_NVG atlas status=%x", glCheckFramebufferStatus(GL_FRAMEBUFFER)); int c = lf_nvg_soma(512, 512, &mx); printf(" pix=%d max=%d err=%x\n", c, mx, glGetError()); glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb); glDeleteFramebuffers(1, &f); (void)s; }
    int c0 = lf_nvg_soma(vp[2], vp[3], &mx); GLenum e1 = glGetError();
    agg_glDrawArrays(mode, first, n); GLenum e2 = glGetError(); int c1 = lf_nvg_soma(vp[2], vp[3], &m2);
    printf("LF_NVG antes=%d/%d depois=%d/%d err=%x/%x\n", c0, mx, c1, m2, e1, e2);
}
#endif
