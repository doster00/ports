/* Gunbrella: diagnóstico de passes caros (GB_FBO_STATS=3). Incluído no xx_gles.h antes do shim_glBindFramebuffer.
 * No quadro 151, cada draw imprime FBO e programa; cada programa novo tem o fonte salvo em ../shaders/prog-<id>.{vs,fs}. */
#ifndef GB_DIAG_H
#define GB_DIAG_H
static int gb_work = 1, gb_fst = -1;
static unsigned long long gb_binds, gb_empty;
static int gb_last_count;
/* GB_DIAG_FRAME=n (padrão 150): quadros n..n+2 do rastreio; o despejo de programas é no quadro n+1. */
static unsigned long long gb_diag_f0(void) { static long long f = -1; if (f < 0) { const char *e = getenv("GB_DIAG_FRAME"); f = e ? atoll(e) : 150; } return (unsigned long long)f; }
static int gb_in_diag(void) { unsigned long long f = xx_gl.total_frames, a = gb_diag_f0(); return f >= a && f < a + 3; }

static void gb_dump_prog(const char *fn, int count) {
    if (gb_fst != 3 || xx_gl.total_frames != gb_diag_f0() + 1) return;
    GLint prog = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    uint64_t g0 = xx_now_ns();
    glFinish();  /* tempo do que veio antes (draw anterior), atribuído na linha anterior */
    GLuint t0 = xx_unit_tex2d[0];
    GLint tw = -1, th = -1, minf = 0, rt = 0;
    static void (*gtlp)(GLenum, GLint, GLenum, GLint *);
    if (!gtlp) gtlp = (void (*)(GLenum, GLint, GLenum, GLint *))eglGetProcAddress("glGetTexLevelParameteriv");
    if (gtlp && xx_cur_act_tex == GL_TEXTURE0) {
        gtlp(GL_TEXTURE_2D, 0, 0x1000, &tw); gtlp(GL_TEXTURE_2D, 0, 0x1001, &th);
        static void (*gtp)(GLenum, GLenum, GLint *);
        if (!gtp) gtp = (void (*)(GLenum, GLenum, GLint *))eglGetProcAddress("glGetTexParameteriv");
        if (gtp) gtp(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &minf);
    }
    static void (*gfap)(GLenum, GLenum, GLenum, GLint *);
    if (!gfap) gfap = (void (*)(GLenum, GLenum, GLenum, GLint *))eglGetProcAddress("glGetFramebufferAttachmentParameteriv");
    if (gfap) gfap(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &rt);
    printf("GBD prev_gpu_us=%llu | draw=%s fbo=%u rt=%d prog=%d tex0=%u %dx%d min=0x%x n=%d\n", (unsigned long long)((xx_now_ns() - g0) / 1000), fn, xx_hw_dfbo, rt, prog, t0, tw, th, minf, gb_last_count);
    gb_last_count = 0;
    (void)count;
    static uint8_t seen[4096];
    if (prog <= 0 || prog >= 4096 || seen[prog]) return;
    seen[prog] = 1;
    static void (*get_att)(GLuint, GLsizei, GLsizei *, GLuint *);
    static void (*get_src)(GLuint, GLsizei, GLsizei *, char *);
    if (!get_att) get_att = (void (*)(GLuint, GLsizei, GLsizei *, GLuint *))eglGetProcAddress("glGetAttachedShaders");
    if (!get_src) get_src = (void (*)(GLuint, GLsizei, GLsizei *, char *))eglGetProcAddress("glGetShaderSource");
    if (!get_att || !get_src) return;
    GLuint sh[4];
    GLsizei n = 0;
    get_att((GLuint)prog, 4, &n, sh);
    static char buf[65536];
    for (GLsizei i = 0; i < n; i++) {
        GLint type = 0;
        glGetShaderiv(sh[i], GL_SHADER_TYPE, &type);
        GLsizei len = 0;
        get_src(sh[i], sizeof(buf), &len, buf);
        char path[128];
        snprintf(path, sizeof(path), "../shaders/prog-%d.%s", prog, type == GL_VERTEX_SHADER ? "vs" : "fs");
        FILE *f = fopen(path, "w");
        if (f) { fwrite(buf, 1, (size_t)len, f); fclose(f); }
    }
}
#endif
