/* Aggelos: contabilidade de memória GL (R36S, 895 MB: o New Game estourava a RAM dentro do driver Mali).
 * AGG_GLMEM=1 liga o log: bytes vivos por textura, buffer e renderbuffer, cada alocação >= 1 MiB e, a cada +16 MiB,
 * um resumo por (largura x altura, formato). Incluído no começo do aggelos_shims.h. */
#ifndef AGGELOS_GLMEM_H
#define AGGELOS_GLMEM_H

#define AGG_GM_MAX 65536U
static uint32_t agg_gm_tex[AGG_GM_MAX];   /* bytes vivos por nome de textura (todos os níveis) */
static uint32_t agg_gm_tex_l0[AGG_GM_MAX];
static uint16_t agg_gm_tex_w[AGG_GM_MAX], agg_gm_tex_h[AGG_GM_MAX];
static uint16_t agg_gm_tex_f[AGG_GM_MAX];
static uint32_t agg_gm_buf[AGG_GM_MAX], agg_gm_rb[AGG_GM_MAX];
static uint64_t agg_gm_total[3], agg_gm_peak, agg_gm_next_dump = 16ULL << 20;
static uint32_t agg_gm_ntex;
static pthread_mutex_t agg_gm_lock = PTHREAD_MUTEX_INITIALIZER;

static int agg_gm_on(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AGG_GLMEM"); v = e && atoi(e) > 0; }
    return v;
}
static double agg_gm_now(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    static double t0; double t = ts.tv_sec + ts.tv_nsec * 1e-9;
    if (t0 == 0) t0 = t;
    return t - t0;
}
static unsigned agg_gm_bpp(GLenum ifmt, GLenum format, GLenum type) {
    switch (type) {
    case GL_UNSIGNED_SHORT_5_6_5: case GL_UNSIGNED_SHORT_4_4_4_4: case GL_UNSIGNED_SHORT_5_5_5_1: return 2;
    case GL_FLOAT: return (format == GL_RGBA ? 16 : format == GL_RGB ? 12 : 4);
    case 0x140B: case 0x8D61: return (format == GL_RGBA ? 8 : 4);
    }
    switch (ifmt) {
    case GL_ALPHA: case GL_LUMINANCE: case 0x1903 /*RED*/: case 0x8229 /*R8*/: return 1;
    case GL_LUMINANCE_ALPHA: case 0x8227 /*RG*/: case 0x822B /*RG8*/: case 0x8D62 /*RGB565*/: case 0x8056 /*RGBA4*/:
    case 0x8057 /*RGB5_A1*/: case 0x81A5 /*DEPTH16*/: return 2;
    case 0x881A /*RGBA16F*/: return 8;
    case 0x8814 /*RGBA32F*/: return 16;
    }
    return 4; /* RGB8 vira 4 no Mali */
}
static void agg_gm_dump(const char *why) {
    /* histograma das texturas vivas por (w,h,fmt) */
    struct { uint16_t w, h, f; uint32_t n; uint64_t b; } k[64];
    unsigned nk = 0; uint64_t other = 0;
    for (unsigned i = 1; i < AGG_GM_MAX; i++) {
        if (!agg_gm_tex[i]) continue;
        unsigned j;
        for (j = 0; j < nk; j++) if (k[j].w == agg_gm_tex_w[i] && k[j].h == agg_gm_tex_h[i] && k[j].f == agg_gm_tex_f[i]) break;
        if (j == nk) { if (nk == 64) { other += agg_gm_tex[i]; continue; } k[nk].w = agg_gm_tex_w[i]; k[nk].h = agg_gm_tex_h[i]; k[nk].f = agg_gm_tex_f[i]; k[nk].n = 0; k[nk].b = 0; nk++; }
        k[j].n++; k[j].b += agg_gm_tex[i];
    }
    printf("AGG_GLMEM_DUMP %s t=%.2f tex=%lluK(%u) buf=%lluK rb=%lluK peak=%lluK\n", why, agg_gm_now(),
           (unsigned long long)(agg_gm_total[0] >> 10), agg_gm_ntex, (unsigned long long)(agg_gm_total[1] >> 10),
           (unsigned long long)(agg_gm_total[2] >> 10), (unsigned long long)(agg_gm_peak >> 10));
    for (unsigned j = 0; j < nk; j++)
        if (k[j].b >= (256U << 10))
            printf("AGG_GLMEM_K %ux%u fmt=0x%x n=%u %lluK\n", k[j].w, k[j].h, k[j].f, k[j].n, (unsigned long long)(k[j].b >> 10));
    if (other) printf("AGG_GLMEM_K outros %lluK\n", (unsigned long long)(other >> 10));
    fflush(stdout);
}
/* kind: 0 textura, 1 buffer, 2 renderbuffer */
static void agg_gm_set(unsigned kind, GLuint id, uint64_t bytes, const char *what, int w, int h, unsigned f) {
    if (!id || id >= AGG_GM_MAX) return;
    pthread_mutex_lock(&agg_gm_lock);
    uint32_t *slot = kind == 0 ? &agg_gm_tex[id] : kind == 1 ? &agg_gm_buf[id] : &agg_gm_rb[id];
    if (kind == 0) { if (!*slot && bytes) agg_gm_ntex++; else if (*slot && !bytes) agg_gm_ntex--; }
    agg_gm_total[kind] += bytes; agg_gm_total[kind] -= *slot;
    *slot = (uint32_t)bytes;
    uint64_t all = agg_gm_total[0] + agg_gm_total[1] + agg_gm_total[2];
    if (all > agg_gm_peak) agg_gm_peak = all;
    if (agg_gm_on()) {
        if (what && bytes >= (1U << 20))
            printf("AGG_GLMEM %s id=%u %dx%d fmt=0x%x %lluK total=%lluK t=%.2f\n", what, id, w, h, f,
                   (unsigned long long)(bytes >> 10), (unsigned long long)(all >> 10), agg_gm_now());
        fflush(stdout);
        if (all >= agg_gm_next_dump) { agg_gm_next_dump = all + (16ULL << 20); agg_gm_dump("subiu"); }
    }
    pthread_mutex_unlock(&agg_gm_lock);
}
static GLuint agg_gm_bound(GLenum binding) { GLint v = 0; glGetIntegerv(binding, &v); return (GLuint)v; }

/* glTexImage2D (direto e pelo GPA): chamado pelo shim_glTexImage2D do runtime (âncora no build.py). */
static void xx_glTexImage2D_impl(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
static void agg_teximage(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border,
                         GLenum format, GLenum type, const void *pixels) {
    xx_glTexImage2D_impl(target, level, ifmt, w, h, border, format, type, pixels);
    if (target != GL_TEXTURE_2D) return;
    GLuint id = agg_gm_bound(GL_TEXTURE_BINDING_2D);
    if (!id || id >= AGG_GM_MAX) return;
    uint64_t b = (uint64_t)w * (uint64_t)h * agg_gm_bpp((GLenum)ifmt, format, type);
    if (level == 0) {
        agg_gm_tex_l0[id] = (uint32_t)b; agg_gm_tex_w[id] = (uint16_t)w; agg_gm_tex_h[id] = (uint16_t)h;
        agg_gm_tex_f[id] = (uint16_t)((type == GL_UNSIGNED_BYTE ? 0 : 0x8000) | (ifmt & 0x7fff));
        agg_gm_set(0, id, b, "tex", w, h, (unsigned)ifmt);
    } else {
        agg_gm_set(0, id, agg_gm_tex[id] + b, NULL, w, h, (unsigned)ifmt);
    }
}

static void *agg_gm_host(const char *name) { return (void *)shim_eglGetProcAddress(name); }
#define AGG_GM_HOST(var, name) static __typeof__(var) var##_fn; if (!var##_fn) var##_fn = (__typeof__(var))agg_gm_host(name)

typedef void (*agg_gm_texstorage_t)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
static agg_gm_texstorage_t agg_gm_ts;
static void agg_glTexStorage2D(GLenum target, GLsizei levels, GLenum ifmt, GLsizei w, GLsizei h) {
    AGG_GM_HOST(agg_gm_ts, "glTexStorage2D");
    agg_gm_ts_fn(target, levels, ifmt, w, h);
    if (target != GL_TEXTURE_2D) return;
    GLuint id = agg_gm_bound(GL_TEXTURE_BINDING_2D);
    uint64_t b = 0, lw = (uint64_t)w, lh = (uint64_t)h;
    for (GLsizei l = 0; l < levels; l++) { b += lw * lh * agg_gm_bpp(ifmt, 0, 0); lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1; }
    if (id && id < AGG_GM_MAX) { agg_gm_tex_w[id] = (uint16_t)w; agg_gm_tex_h[id] = (uint16_t)h; agg_gm_tex_f[id] = (uint16_t)(0x4000 | (ifmt & 0x3fff)); }
    agg_gm_set(0, id, b, "texstorage", w, h, ifmt);
}
typedef void (*agg_gm_ctex_t)(GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const void *);
static agg_gm_ctex_t agg_gm_ct;
static void agg_glCompressedTexImage2D(GLenum target, GLint level, GLenum ifmt, GLsizei w, GLsizei h, GLint border,
                                       GLsizei size, const void *data) {
    AGG_GM_HOST(agg_gm_ct, "glCompressedTexImage2D");
    agg_gm_ct_fn(target, level, ifmt, w, h, border, size, data);
    GLuint id = agg_gm_bound(GL_TEXTURE_BINDING_2D);
    if (id && id < AGG_GM_MAX && level == 0) { agg_gm_tex_w[id] = (uint16_t)w; agg_gm_tex_h[id] = (uint16_t)h; agg_gm_tex_f[id] = (uint16_t)(ifmt & 0xffff); }
    agg_gm_set(0, id, (level == 0 ? 0 : (id < AGG_GM_MAX ? agg_gm_tex[id] : 0)) + (uint64_t)size, level == 0 ? "ctex" : NULL, w, h, ifmt);
}
typedef void (*agg_gm_mip_t)(GLenum);
static agg_gm_mip_t agg_gm_mip;
static void agg_glGenerateMipmap(GLenum target) {
    AGG_GM_HOST(agg_gm_mip, "glGenerateMipmap");
    agg_gm_mip_fn(target);
    GLuint id = agg_gm_bound(GL_TEXTURE_BINDING_2D);
    if (target == GL_TEXTURE_2D && id && id < AGG_GM_MAX)
        agg_gm_set(0, id, (uint64_t)agg_gm_tex_l0[id] * 4 / 3, "mipmap", agg_gm_tex_w[id], agg_gm_tex_h[id], agg_gm_tex_f[id]);
}
typedef void (*agg_gm_bufdata_t)(GLenum, GLsizeiptr, const void *, GLenum);
static agg_gm_bufdata_t agg_gm_bd;
static void agg_glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage) {
    AGG_GM_HOST(agg_gm_bd, "glBufferData");
    agg_gm_bd_fn(target, size, data, usage);
    GLenum bind = target == GL_ARRAY_BUFFER ? GL_ARRAY_BUFFER_BINDING : target == GL_ELEMENT_ARRAY_BUFFER ? GL_ELEMENT_ARRAY_BUFFER_BINDING :
                  target == 0x8A11 ? 0x8A28 : target == 0x88EB ? 0x88ED : target == 0x88EC ? 0x88EF : 0;
    if (bind) agg_gm_set(1, agg_gm_bound(bind), (uint64_t)size, "buf", (int)target, 0, usage);
}
typedef void (*agg_gm_rbs_t)(GLenum, GLenum, GLsizei, GLsizei);
static agg_gm_rbs_t agg_gm_rbs;
static void agg_glRenderbufferStorage(GLenum t, GLenum fmt, GLsizei w, GLsizei h) {
    AGG_GM_HOST(agg_gm_rbs, "glRenderbufferStorage");
    agg_gm_rbs_fn(t, fmt, w, h);
    agg_gm_set(2, agg_gm_bound(GL_RENDERBUFFER_BINDING), (uint64_t)w * h * agg_gm_bpp(fmt, 0, 0), "rb", w, h, fmt);
}
typedef void (*agg_gm_del_t)(GLsizei, const GLuint *);
static agg_gm_del_t agg_gm_db, agg_gm_dr;
static void agg_glDeleteBuffers(GLsizei n, const GLuint *ids) {
    AGG_GM_HOST(agg_gm_db, "glDeleteBuffers");
    for (GLsizei i = 0; ids && i < n; i++) agg_gm_set(1, ids[i], 0, NULL, 0, 0, 0);
    agg_gm_db_fn(n, ids);
}
static void agg_glDeleteRenderbuffers(GLsizei n, const GLuint *ids) {
    AGG_GM_HOST(agg_gm_dr, "glDeleteRenderbuffers");
    for (GLsizei i = 0; ids && i < n; i++) agg_gm_set(2, ids[i], 0, NULL, 0, 0, 0);
    agg_gm_dr_fn(n, ids);
}
static void agg_gm_tex_deleted(GLsizei n, const GLuint *ids) {
    for (GLsizei i = 0; ids && i < n; i++) agg_gm_set(0, ids[i], 0, NULL, 0, 0, 0);
}

/* glTexSubImage2D numa textura grande (atlas 2048x2048 = 16 MiB) já usada por draws ainda não executados: o Mali
 * copia a textura inteira (copy-on-write) a cada atualização; no carregamento de um nível são centenas no mesmo quadro.
 * AGG_TEXSUB_SYNC (padrão 2): 0 nada, 1 glFlush, 2 glFinish antes da atualização, só se houve draw desde a última sincronização
 * e a textura tem >= AGG_TEXSUB_MIN_KB (padrão 4096). Âncora no build.py (shim_glTexSubImage2D). */
static uint64_t agg_gm_draws, agg_gm_draws_synced, agg_ts_calls, agg_ts_big, agg_ts_sync;
static unsigned lf_cnt[8];
static void agg_texsub_before(GLenum target, GLsizei w, GLsizei h) {
    static int mode = -1; static uint64_t min_b;
    if (mode < 0) {
        const char *e = getenv("AGG_TEXSUB_SYNC"); mode = e ? atoi(e) : 2; /* padrão 2: R36S estourava a RAM no New Game */
        e = getenv("AGG_TEXSUB_MIN_KB"); min_b = (uint64_t)(e ? atoi(e) : 4096) << 10;
        printf("AGG_TEXSUB_SYNC mode=%d min=%lluK\n", mode, (unsigned long long)(min_b >> 10));
    }
    agg_ts_calls++; lf_cnt[3]++;
    if (target != GL_TEXTURE_2D) return;
    unsigned unit = xx_cur_act_tex >= 0x84C0U ? (unsigned)(xx_cur_act_tex - 0x84C0U) : 0;
    GLuint id = unit < 16U ? xx_unit_tex2d[unit] : 0;
    if (!id || id >= AGG_GM_MAX || agg_gm_tex_l0[id] < min_b) return;
    agg_ts_big++;
    if (mode > 0 && agg_gm_draws != agg_gm_draws_synced) {
        agg_gm_draws_synced = agg_gm_draws; agg_ts_sync++;
        if (mode >= 2) glFinish(); else glFlush();
    }
    if (agg_gm_on() && (agg_ts_big & 63) == 1) {
        printf("AGG_TEXSUB id=%u %dx%d calls=%llu big=%llu sync=%llu draws=%llu t=%.2f\n", id, w, h, (unsigned long long)agg_ts_calls,
               (unsigned long long)agg_ts_big, (unsigned long long)agg_ts_sync, (unsigned long long)agg_gm_draws, agg_gm_now());
        fflush(stdout);
    }
}

/* nome pedido ao GPA -> invólucro (NULL = não é daqui) */
static void (*agg_gm_gpa(const char *p))(void) {
    if (!strcmp(p, "glTexStorage2D") || !strcmp(p, "glTexStorage2DEXT")) return (void (*)(void))agg_glTexStorage2D;
    if (!strcmp(p, "glCompressedTexImage2D") || !strcmp(p, "glCompressedTexImage2DARB")) return (void (*)(void))agg_glCompressedTexImage2D;
    if (!strcmp(p, "glGenerateMipmap") || !strcmp(p, "glGenerateMipmapEXT")) return (void (*)(void))agg_glGenerateMipmap;
    if (!strcmp(p, "glBufferData") || !strcmp(p, "glBufferDataARB")) return (void (*)(void))agg_glBufferData;
    if (!strcmp(p, "glRenderbufferStorage") || !strcmp(p, "glRenderbufferStorageEXT")) return (void (*)(void))agg_glRenderbufferStorage;
    if (!strcmp(p, "glDeleteBuffers") || !strcmp(p, "glDeleteBuffersARB")) return (void (*)(void))agg_glDeleteBuffers;
    if (!strcmp(p, "glDeleteRenderbuffers") || !strcmp(p, "glDeleteRenderbuffersEXT")) return (void (*)(void))agg_glDeleteRenderbuffers;
    return NULL;
}

#endif
