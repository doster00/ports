/* Aggelos: entradas do opengl.nss que o 20XX não usava. Incluído no xx_gles.h antes do xx_entries.h. */
#ifndef AGGELOS_SHIMS_H
#define AGGELOS_SHIMS_H

#include "aggelos_glmem.h"

/* O contexto é do host (SDL/EGL do xx_gles.h); liberar a thread do guest não deve derrubá-lo. */
static EGLBoolean shim_eglReleaseThread(void) { return EGL_TRUE; }
/* Estado puro: o xx_gles.h não renomeia texturas nem inverte o FBO no eixo Y ao desenhar. */
static void shim_glCullFace(GLenum mode) { glCullFace(mode); }
static void shim_glFrontFace(GLenum mode) { glFrontFace(mode); }
static GLboolean shim_glIsTexture(GLuint texture) { return glIsTexture(texture); }

/* O runtime Clickteam do Switch carrega o GL com GLEW e chama funções do GL 4.x sem conferir a versão
 * (ex.: glProgramParameteri logo depois de compilar). Com a versão real do Mali ("OpenGL ES 3.2") o GLEW nem pede
 * essas funções e o ponteiro fica nulo. O guest passa a ver GL 4.5; o host continua usando a string real. */
/* O GLEW carrega as funções de cada extensão ARB só se ela for anunciada. Estas têm no GLES 3.2 as mesmas funções
 * com o mesmo nome (sem sufixo ARB), então anunciá-las faz o GLEW pedir ao GPA o que o host realmente tem. */
static const char *const agg_extra_ext[] = {
    "GL_ARB_get_program_binary", "GL_ARB_vertex_array_object", "GL_ARB_framebuffer_object", "GL_ARB_map_buffer_range",
    "GL_ARB_uniform_buffer_object", "GL_ARB_sampler_objects", "GL_ARB_texture_storage", "GL_ARB_invalidate_subdata",
    "GL_ARB_separate_shader_objects", "GL_ARB_ES2_compatibility", "GL_ARB_ES3_compatibility", "GL_ARB_copy_buffer",
    "GL_ARB_sync", "GL_ARB_vertex_attrib_binding", "GL_ARB_explicit_attrib_location", "GL_ARB_texture_non_power_of_two",
    "GL_ARB_texture_rg", "GL_ARB_half_float_vertex", "GL_ARB_depth_texture",
};
#define AGG_EXTRA_EXT (sizeof(agg_extra_ext) / sizeof(agg_extra_ext[0]))

static const GLubyte *agg_glGetString(GLenum name) {
    if (name == GL_VERSION) return (const GLubyte *)"4.5.0 NVIDIA (Aggelos sobre GLES)";
    if (name == GL_SHADING_LANGUAGE_VERSION) return (const GLubyte *)"4.50 NVIDIA";
    if (name == GL_EXTENSIONS) {
        static char *all;
        if (!all) {
            const char *base = (const char *)shim_glGetString(GL_EXTENSIONS);
            size_t n = (base ? strlen(base) : 0) + 2;
            for (size_t i = 0; i < AGG_EXTRA_EXT; i++) n += strlen(agg_extra_ext[i]) + 1;
            char *b = (char *)malloc(n);
            if (!b) return (const GLubyte *)base;
            strcpy(b, base ? base : "");
            for (size_t i = 0; i < AGG_EXTRA_EXT; i++) { strcat(b, " "); strcat(b, agg_extra_ext[i]); }
            all = b;
        }
        return (const GLubyte *)all;
    }
    return shim_glGetString(name);
}
static const GLubyte *agg_glGetStringi(GLenum name, GLuint index) {
    if (name == GL_EXTENSIONS) {
        GLint n = 0;
        shim_glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        if (index >= (GLuint)n && index - (GLuint)n < AGG_EXTRA_EXT) return (const GLubyte *)agg_extra_ext[index - n];
    }
    return shim_glGetStringi(name, index);
}
static void agg_glGetIntegerv(GLenum pname, GLint *data) {
    if (data && pname == GL_MAJOR_VERSION) { *data = 4; return; }
    if (data && pname == GL_MINOR_VERSION) { *data = 5; return; }
    shim_glGetIntegerv(pname, data);
    if (data && pname == GL_NUM_EXTENSIONS) *data += (GLint)AGG_EXTRA_EXT;
}

/* O Clickteam reaplica MIN/MAG_FILTER (e wrap) da textura em cada sprite (~450 por quadro); no Mali cada chamada
 * revalida a textura e o draw seguinte percorre uma lista que cresce no quadro (perf: ~45% da thread principal).
 * Cache por nome de textura: valor igual ao já aplicado não vai ao driver. AGG_TEXPARAM_CACHE=0 desliga. */
#define AGG_TP_MAX 65536U
static int32_t agg_tp_val[AGG_TP_MAX][4];
static uint8_t agg_tp_ok[AGG_TP_MAX];
static int agg_tp_slot(GLenum pname) {
    switch (pname) {
    case GL_TEXTURE_MIN_FILTER: return 0;
    case GL_TEXTURE_MAG_FILTER: return 1;
    case GL_TEXTURE_WRAP_S: return 2;
    case GL_TEXTURE_WRAP_T: return 3;
    }
    return -1;
}
static int agg_tp_enabled(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AGG_TEXPARAM_CACHE"); v = !(e && !strcmp(e, "0")); }
    return v;
}
static uint64_t agg_tp_skipped, agg_tp_passed;
static void agg_glTexParameteri(GLenum target, GLenum pname, GLint param) {
    int slot = agg_tp_slot(pname);
    unsigned unit = xx_cur_act_tex >= 0x84C0U ? (unsigned)(xx_cur_act_tex - 0x84C0U) : 0;
    GLuint tex = (target == GL_TEXTURE_2D && unit < 16U) ? xx_unit_tex2d[unit] : 0;
    {   static unsigned dbg;
        if (dbg < 12) { dbg++; printf("AGG_TEXPARAM_CALL target=0x%x pname=0x%x param=0x%x act=0x%x tex=%u\n", target, pname, param, xx_cur_act_tex, tex); }
    }
    if (agg_tp_enabled() && slot >= 0 && tex && tex < AGG_TP_MAX) {
        uint8_t bit = (uint8_t)(1U << slot);
        if ((agg_tp_ok[tex] & bit) && agg_tp_val[tex][slot] == param) {
            if ((++agg_tp_skipped & 0xffffU) == 0)
                printf("AGG_TEXPARAM skipped=%llu passed=%llu\n", (unsigned long long)agg_tp_skipped, (unsigned long long)agg_tp_passed);
            return;
        }
        agg_tp_val[tex][slot] = param;
        agg_tp_ok[tex] |= bit;
    }
    agg_tp_passed++;
    shim_glTexParameteri(target, pname, param);
}
static void agg_glDeleteTextures(GLsizei n, const GLuint *textures) {
    for (GLsizei i = 0; textures && i < n; i++)
        if (textures[i] < AGG_TP_MAX) agg_tp_ok[textures[i]] = 0;
    agg_gm_tex_deleted(n, textures);
    shim_glDeleteTextures(n, textures);
}
static void agg_glGenTextures(GLsizei n, GLuint *textures) {
    shim_glGenTextures(n, textures);
    for (GLsizei i = 0; textures && i < n; i++)
        if (textures[i] < AGG_TP_MAX) agg_tp_ok[textures[i]] = 0;
}

/* Experimento de desempenho: glFlush a cada AGG_FLUSH_EVERY draws (0 = desligado). */
static unsigned agg_flush_every(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AGG_FLUSH_EVERY"); v = e ? atoi(e) : 0; if (v < 0) v = 0; }
    return (unsigned)v;
}
static void agg_glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    static unsigned n;
    shim_glDrawArrays(mode, first, count);
    agg_gm_draws++;
    unsigned every = agg_flush_every();
    if (every && ++n >= every) { n = 0; glFlush(); }
}

/* O jogo pede eglSwapInterval pelo GPA; o intervalo do host fica com o port (AGG_SWAP_INTERVAL, padrão 1). */
static EGLBoolean agg_eglSwapInterval(EGLDisplay dpy, EGLint interval) {
    (void)dpy;
    static EGLint last = -12345;
    if (interval != last) { last = interval; printf("AGG_SWAP_INTERVAL guest=%d\n", interval); }
    return EGL_TRUE;
}

/* Funções que o host não tem viram stubs que devolvem 0 e registram o nome na primeira chamada. */
#include "aggelos_nullfns.h"   /* gerado pelo build.py: AGG_NULLFN_COUNT, agg_nullfns[] */
static const char *agg_null_names[AGG_NULLFN_COUNT];
static unsigned agg_null_used;
static pthread_mutex_t agg_null_lock = PTHREAD_MUTEX_INITIALIZER;
static void agg_null_hit(unsigned i) {
    static unsigned char seen[AGG_NULLFN_COUNT];
    if (i < AGG_NULLFN_COUNT && !seen[i]) {
        seen[i] = 1;
        printf("AGG_GL_NULL_CALL %s\n", agg_null_names[i] ? agg_null_names[i] : "?");
    }
}

/* GL 4.5 glClipControl -> GL_EXT_clip_control do Mali (mesmos enums). */
static void agg_glClipControl(GLenum origin, GLenum depth) {
    static void (*fn)(GLenum, GLenum);
    static int tried;
    if (!tried) {
        tried = 1;
        fn = (void (*)(GLenum, GLenum))eglGetProcAddress("glClipControlEXT");
        printf("AGG_CLIP_CONTROL host=%s\n", fn ? "glClipControlEXT" : "ausente");
    }
    static GLenum last_o, last_d;
    if (origin != last_o || depth != last_d) {
        last_o = origin; last_d = depth;
        printf("AGG_CLIP_CONTROL origin=0x%x depth=0x%x\n", origin, depth);
    }
    if (fn) fn(origin, depth);
}

/* Ponteiros __glewXxx do main: os que o glewInit não carregar continuam apontando para um trampolim (agg_lazy.S)
 * que resolve o nome pelo agg_eglGetProcAddress na 1.ª chamada, grava o ponteiro e segue com os mesmos argumentos. */
#include "aggelos_glew.h"
extern char agg_lazy_stubs[];
static void (*agg_eglGetProcAddress(const char *procname))(void);
uint64_t agg_lazy_resolve(uint64_t i) {
    if (i >= AGG_GLEW_COUNT) stop("AGG_LAZY_INDEX", i, 0, 24);
    void (*fn)(void) = agg_eglGetProcAddress(agg_glew_ptrs[i].name);
    if (!fn) stop("AGG_LAZY_UNRESOLVED", agg_glew_ptrs[i].addr, i, 24);
    *(volatile uint64_t *)(uintptr_t)agg_glew_ptrs[i].addr = (uint64_t)(uintptr_t)fn;
    printf("AGG_LAZY %s -> %p\n", agg_glew_ptrs[i].name, (void *)fn);
    return (uint64_t)(uintptr_t)fn;
}

/* O SDK zera a .bss do main depois do loader; por isso o preenchimento acontece no 1.º pedido ao GPA (dentro do
 * glewInit, que só grava os ponteiros que ele mesmo carrega). */
static void agg_glew_prefill(void) {
    static int done;
    if (done) return;
    done = 1;
    volatile uint8_t *experimental = (volatile uint8_t *)(uintptr_t)AGG_GLEW_EXPERIMENTAL_ADDR;
    unsigned filled = 0;
    for (unsigned i = 0; i < AGG_GLEW_COUNT; i++) {
        volatile uint64_t *p = (volatile uint64_t *)(uintptr_t)agg_glew_ptrs[i].addr;
        if (!*p) { *p = (uint64_t)(uintptr_t)(agg_lazy_stubs + 8 * i); filled++; }
    }
    printf("AGG_GLEW experimental=%u lazy-pointers=%u/%u\n", (unsigned)*experimental, filled, (unsigned)AGG_GLEW_COUNT);
}

/* Chamado pelo loader depois dos ganchos, antes da 1.ª instrução do jogo. */
/* Prefetch nos laços do motor de eventos (floresta: 750 "obstacle", faltas de L2 em série no A53 em ordem;
 * experiments/2026-12-02-floresta-objetos.md). AGG_PREFETCH = máscara: 1 = laço 0x81388a8 (lista do oi, próximo em +30),
 * 2 = laço 0x813b598 (lista de selecionados, próximo em +2). Padrão: 7 (AGG_PREFETCH=0 desliga). Trampolins nos últimos 256 bytes do
 * main.text (sobra zerada da última página; os stubs de TLS usam o começo dessa sobra e já foram instalados). */
#define AGG_PF_TEXT_END 0x82ec000ULL
#define AGG_PF_POOL (AGG_PF_TEXT_END - 256)
static uint32_t agg_pf_branch(uint64_t from, uint64_t to) { return 0x14000000U | (uint32_t)(((int64_t)(to - from) >> 2) & 0x3ffffff); }
static unsigned agg_ev_env_mode(void); /* agg_evfast.h: com AGG_EVFAST o laço 1 usa o prefetch por tabela */
static void agg_prefetch_install(void) {
    const char *e = getenv("AGG_PREFETCH");
    unsigned mask = e ? (unsigned)strtoul(e, NULL, 0) : 7; /* padrão 7 aprovado pelo doster00 em 02/12/2026; AGG_PREFETCH=0 desliga */
    if (!mask) return;
    static const uint32_t t1[] = {0xf8686937U, 0xf9804ae0U, 0x79803ee8U, 0xb7f800c8U, 0xd37ced08U, 0xf8686928U,
                                  0xb4000068U, 0xf9800d00U, 0xf9804900U};
    static const uint32_t t2[] = {0xf8696940U, 0xb4000120U, 0xf9804c00U, 0x79800409U, 0xb7f800c9U, 0xd37ced29U,
                                  0xf8696949U, 0xb4000069U, 0xf9800120U, 0xf9804d20U};
    /* 4: laço 1 também com a linha +272 do próximo. 8: laço 2 com 2 objetos de antecedência + bloco de valores
     * (x0+[x0+152]) do próximo; usa x11, morto em todos os caminhos depois de 0x813b59c. */
    static const uint32_t t1b[] = {0xf8686937U, 0xf9804ae0U, 0x79803ee8U, 0xb7f800e8U, 0xd37ced08U, 0xf8686928U,
                                   0xb4000088U, 0xf9800d00U, 0xf9804900U, 0xf9808900U};
    static const uint32_t t2d[] = {0xf8696940U, 0xb4000220U, 0x79800409U, 0xb7f801e9U, 0xd37ced29U, 0xf8696949U,
                                   0xb4000189U, 0xb980992bU, 0x3400006bU, 0x8b0b012bU, 0xf9800160U, 0x7980052bU,
                                   0xb7f800cbU, 0xd37ced6bU, 0xf86b694bU, 0xb400006bU, 0xf9800160U, 0xf9804d60U};
    struct { unsigned bit; uint64_t site; uint32_t expect[2]; const uint32_t *code; unsigned n; uint64_t tramp; } s[2] = {
        {1 | 4, 0x81388a8ULL, {0xf8686937U, 0xf90027f7U}, (mask & 4) ? t1b : t1, (mask & 4) ? 10 : 9, AGG_PF_POOL},
        {2 | 8, 0x813b598ULL, {0xf8696940U, 0xb5fffce0U}, (mask & 8) ? t2d : t2, (mask & 8) ? 18 : 10, AGG_PF_POOL + 128},
    };
    uint8_t *pool = (uint8_t *)(uintptr_t)AGG_PF_POOL;
    for (unsigned i = 0; i < 256; i++) if (pool[i]) { printf("AGG_PREFETCH skip: sobra do texto não zerada (+%u)\n", i); return; }
    void *tp = (void *)(uintptr_t)(AGG_PF_POOL & ~4095ULL);
    if (mprotect(tp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_PREFETCH_MPROTECT_RW", AGG_PF_POOL, errno, 21);
    for (unsigned k = 0; k < 2; k++) {
        if (!(mask & s[k].bit)) continue;
        if (k == 0 && agg_ev_env_mode()) continue;
        uint32_t *site = (uint32_t *)(uintptr_t)s[k].site, *t = (uint32_t *)(uintptr_t)s[k].tramp;
        if (site[0] != s[k].expect[0] || site[1] != s[k].expect[1]) stop("AGG_PREFETCH_OPCODE_MISMATCH", s[k].site, site[0], 24);
        memcpy(t, s[k].code, s[k].n * 4);
        t[s[k].n] = agg_pf_branch(s[k].tramp + s[k].n * 4, s[k].site + 4);
        __builtin___clear_cache((char *)t, (char *)(t + s[k].n + 1));
        void *sp = (void *)(uintptr_t)(s[k].site & ~4095ULL);
        if (mprotect(sp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_PREFETCH_MPROTECT_RW", s[k].site, errno, 21);
        site[0] = agg_pf_branch(s[k].site, s[k].tramp);
        __builtin___clear_cache((char *)site, (char *)(site + 1));
        if (mprotect(sp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_PREFETCH_MPROTECT_RX", s[k].site, errno, 21);
        printf("AGG_PREFETCH bits=%u site=0x%llx tramp=0x%llx\n", mask & s[k].bit, (unsigned long long)s[k].site, (unsigned long long)s[k].tramp);
    }
    if (mprotect(tp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_PREFETCH_MPROTECT_RX", AGG_PF_POOL, errno, 21);
}

/* Filtro de candidatos na condição "objeto colide com objeto" (função 0x8138710 do main; experiments/2026-12-02-floresta-colfilt.md).
 * O laço 0x81388a0 empilha TODOS os objetos do tipo alvo (vila da floresta: 750 "obstacle") como candidatos, para cada sujeito,
 * e o teste de colisão (0x815f910) descarta os distantes depois. Aqui, para tipos com >= 128 objetos: lista compacta por quadro
 * (ponteiro, x, y, raio) e só os próximos do sujeito passam pelas mesmas checagens do laço original (+0x94 bit 0, camada +0x9c,
 * +0x90 & 0x230, sprite +0x110, 0x2024/0x1000). Raio = |hot|+|tam| do objeto e do sprite × max(1, escalas) + 48 px por lado:
 * cobre rotação e a defasagem sprite/objeto. Vetor sem capacidade ou lista grande demais → caminho original (retorna 0).
 * AGG_COLFILT: 0 = desligado (padrão até medir), 1 = ligado, 2 = ligado + estatística a cada 120 quadros. */
#define AGG_CF_SITE 0x8138894ULL
#define AGG_CF_TRAMP (AGG_PF_POOL + 48)
#define AGG_CF_MAX 4096
struct agg_cf_ent { uint8_t *obj; int32_t x, y, r, pad_; };
struct agg_cf_slot { uint8_t *oe; uint64_t frame; int32_t count, n; int16_t first; struct agg_cf_ent e[AGG_CF_MAX]; };
static struct agg_cf_slot agg_cf_slots[2];
static unsigned agg_cf_next, agg_cf_verbose;
static uint64_t agg_cf_st[5], agg_cf_last_print;
static void *agg_cf_a[AGG_CF_MAX * 2];
static uint8_t *agg_cf_b[AGG_CF_MAX];
static int64_t agg_cf_abs(int64_t v) { return v < 0 ? -v : v; }
static int32_t agg_cf_radius(const uint8_t *o) {
    int64_t r = agg_cf_abs(*(const int32_t *)(o + 0x70)) + agg_cf_abs(*(const int32_t *)(o + 0x74)) +
                agg_cf_abs(*(const int32_t *)(o + 0x78)) + agg_cf_abs(*(const int32_t *)(o + 0x7c));
    const uint8_t *spr = *(uint8_t *const *)(o + 0x110);
    if (spr) r += agg_cf_abs(*(const int32_t *)(spr + 0x38)) + agg_cf_abs(*(const int32_t *)(spr + 0x3c)) +
                  agg_cf_abs(*(const int32_t *)(spr + 0x40)) + agg_cf_abs(*(const int32_t *)(spr + 0x44));
    float sx = *(const float *)(o + 0x120), sy = *(const float *)(o + 0x124), f = 1.0f;
    if (!(sx >= -16.0f && sx <= 16.0f && sy >= -16.0f && sy <= 16.0f) || r > (1 << 24)) return 1 << 28; /* estranho: nunca filtra */
    if (sx > f) f = sx;
    if (-sx > f) f = -sx;
    if (sy > f) f = sy;
    if (-sy > f) f = -sy;
    return (int32_t)((float)r * f) + 48;
}
__attribute__((used)) int agg_colf(uint8_t *oe, uint8_t *subj, uint8_t *rh, int32_t layer) {
    int32_t count = *(int32_t *)(oe + 0x1c);
    int16_t first = *(int16_t *)(oe + 0x12);
    uint8_t *objl = *(uint8_t **)(rh + 0x1c88);
    uint64_t frame = xx_gl.total_frames;
    agg_cf_st[0]++;
    if (agg_cf_verbose && frame != agg_cf_last_print && frame % 120 == 0) {
        agg_cf_last_print = frame;
        printf("AGG_COLFILT frame=%llu calls=%llu fallback=%llu rebuild=%llu cand=%llu kept=%llu\n", (unsigned long long)frame,
               (unsigned long long)agg_cf_st[0], (unsigned long long)agg_cf_st[1], (unsigned long long)agg_cf_st[2],
               (unsigned long long)agg_cf_st[3], (unsigned long long)agg_cf_st[4]);
    }
    struct agg_cf_slot *s = NULL;
    for (unsigned i = 0; i < 2; i++) if (agg_cf_slots[i].oe == oe) s = &agg_cf_slots[i];
    if (!s) { s = &agg_cf_slots[agg_cf_next++ & 1]; s->oe = oe; s->frame = ~0ULL; }
    if (s->frame != frame || s->count != count || s->first != first) {
        int32_t n = 0;
        for (int32_t num = first; num >= 0; ) {
            if (n >= AGG_CF_MAX) { s->oe = NULL; agg_cf_st[1]++; return 0; }
            uint8_t *o = *(uint8_t **)(objl + (int64_t)num * 16);
            s->e[n].obj = o; s->e[n].x = *(int32_t *)(o + 0x64); s->e[n].y = *(int32_t *)(o + 0x6c); s->e[n].r = agg_cf_radius(o);
            n++; num = *(int16_t *)(o + 0x1e);
        }
        s->n = n; s->count = count; s->first = first; s->frame = frame; agg_cf_st[2]++;
    }
    const int32_t sx = *(int32_t *)(subj + 0x64), sy = *(int32_t *)(subj + 0x6c), sr = agg_cf_radius(subj);
    const int subj_b8 = (*(uint16_t *)(subj + 0xb8) & 0x1000) != 0;
    unsigned na = 0, nb = 0;
    for (int32_t i = 0; i < s->n; i++) {
        const struct agg_cf_ent *e = &s->e[i];
        const int64_t lim = (int64_t)e->r + sr;
        if (agg_cf_abs((int64_t)e->x - sx) > lim || agg_cf_abs((int64_t)e->y - sy) > lim) continue;
        uint8_t *o = e->obj;
        const int32_t h94 = *(int16_t *)(o + 0x94);
        if (h94 & 1) continue;
        if (*(int32_t *)(o + 0x9c) != layer) continue;
        if (*(uint16_t *)(o + 0x90) & 0x230) {
            void *spr = *(void **)(o + 0x110);
            if (spr) { agg_cf_a[2 * na] = spr; agg_cf_a[2 * na + 1] = o; na++; continue; }
            if (!((h94 & 0x2024) == 0 && subj_b8)) continue;
        }
        agg_cf_b[nb++] = o;
    }
    uint8_t **va = *(uint8_t ***)(rh + 0x1ca0), **vb = *(uint8_t ***)(rh + 0x1ca8);
    if ((size_t)(va[2] - va[1]) < (size_t)na * 16 || (size_t)(vb[2] - vb[1]) < (size_t)nb * 8) { agg_cf_st[1]++; return 0; }
    memcpy(va[1], agg_cf_a, (size_t)na * 16); va[1] += (size_t)na * 16;
    memcpy(vb[1], agg_cf_b, (size_t)nb * 8); vb[1] += (size_t)nb * 8;
    agg_cf_st[3] += (uint64_t)s->n; agg_cf_st[4] += na + nb;
    return 1;
}
/* Ponte guest → host: preserva x0–x15, x18, x30 (a função 0x8138710 não usa x16/x17); resultado em w16. */
__asm__(".text\n.p2align 4\n.globl agg_colf_stub\nagg_colf_stub:\n"
        " sub sp, sp, #160\n stp x0, x1, [sp]\n stp x2, x3, [sp, #16]\n stp x4, x5, [sp, #32]\n stp x6, x7, [sp, #48]\n"
        " stp x8, x9, [sp, #64]\n stp x10, x11, [sp, #80]\n stp x12, x13, [sp, #96]\n stp x14, x15, [sp, #112]\n stp x18, x30, [sp, #128]\n"
        " mov x0, x8\n mov x1, x20\n mov x2, x27\n mov w3, w21\n bl agg_colf\n mov w16, w0\n"
        " ldp x0, x1, [sp]\n ldp x2, x3, [sp, #16]\n ldp x4, x5, [sp, #32]\n ldp x6, x7, [sp, #48]\n"
        " ldp x8, x9, [sp, #64]\n ldp x10, x11, [sp, #80]\n ldp x12, x13, [sp, #96]\n ldp x14, x15, [sp, #112]\n ldp x18, x30, [sp, #128]\n"
        " add sp, sp, #160\n ret\n");
extern void agg_colf_stub(void);
static void agg_colfilt_install(void) {
    const char *e = getenv("AGG_COLFILT");
    unsigned mode = e ? (unsigned)strtoul(e, NULL, 0) : 0;
    if (!mode) return;
    agg_cf_verbose = mode >= 2;
    uint32_t *site = (uint32_t *)(uintptr_t)AGG_CF_SITE, *t = (uint32_t *)(uintptr_t)AGG_CF_TRAMP;
    if (site[0] != 0xb9401d09U || site[1] != 0x34000729U) stop("AGG_COLFILT_OPCODE_MISMATCH", AGG_CF_SITE, site[0], 24);
    for (unsigned i = 0; i < 48; i++) if (((uint8_t *)t)[i]) { printf("AGG_COLFILT skip: sobra ocupada (+%u)\n", i); return; }
    void *tp = (void *)(uintptr_t)(AGG_CF_TRAMP & ~4095ULL), *sp = (void *)(uintptr_t)(AGG_CF_SITE & ~4095ULL);
    if (mprotect(tp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_COLFILT_MPROTECT_RW", AGG_CF_TRAMP, errno, 21);
    t[0] = 0xb9401d09U;                                       /* ldr w9, [x8, #0x1c]  (original) */
    t[1] = 0x7102013fU;                                       /* cmp w9, #128 */
    t[2] = 0x540000ebU;                                       /* b.lt t+36 */
    t[3] = 0xa9bf7bfdU;                                       /* stp x29, x30, [sp, #-16]! */
    t[4] = 0x580000d0U;                                       /* ldr x16, t+40 */
    t[5] = 0xd63f0200U;                                       /* blr x16 */
    t[6] = 0xa8c17bfdU;                                       /* ldp x29, x30, [sp], #16 */
    t[7] = 0x34000050U;                                       /* cbz w16, t+36 */
    t[8] = agg_pf_branch(AGG_CF_TRAMP + 32, 0x813897cULL);    /* filtrado: próximo tipo da lista */
    t[9] = agg_pf_branch(AGG_CF_TRAMP + 36, AGG_CF_SITE + 4); /* caminho original: cbz w9 ... */
    uint64_t addr = (uint64_t)(uintptr_t)agg_colf_stub;
    memcpy(&t[10], &addr, 8);
    __builtin___clear_cache((char *)t, (char *)(t + 12));
    if (mprotect(tp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_COLFILT_MPROTECT_RX", AGG_CF_TRAMP, errno, 21);
    if (mprotect(sp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_COLFILT_MPROTECT_RW", AGG_CF_SITE, errno, 21);
    site[0] = agg_pf_branch(AGG_CF_SITE, AGG_CF_TRAMP);
    __builtin___clear_cache((char *)site, (char *)(site + 1));
    if (mprotect(sp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_COLFILT_MPROTECT_RX", AGG_CF_SITE, errno, 21);
    printf("AGG_COLFILT mode=%u site=0x%llx tramp=0x%llx stub=%p\n", mode, (unsigned long long)AGG_CF_SITE,
           (unsigned long long)AGG_CF_TRAMP, (void *)agg_colf_stub);
}

/* Estatística (só leitura) da seleção de objetos do motor de eventos (experiments/2026-12-02-floresta-selstat.md).
 * Ganchos na entrada de 0x8161570 ("selecionar objetos do oi/qualificador": se o carimbo do oi != evento atual rh+0x17c,
 * refaz a lista de selecionados percorrendo TODOS os objetos) e de 0x813b450 (condição "valor alterável compara",
 * laço 0x813b4c0 sobre os selecionados). AGG_SELSTAT=1 imprime a cada 120 quadros as chaves mais caras. Padrão desligado. */
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
#define AGG_SS_N 512
struct agg_ss_ent { uint64_t key, calls, walks, objs; };
static struct agg_ss_ent agg_ss_sel[AGG_SS_N], agg_ss_alt[AGG_SS_N];
static uint64_t agg_ss_frame0, agg_ss_lastf;
static int agg_ss_verbose_types = 1;
static struct agg_ss_ent *agg_ss_get(struct agg_ss_ent *t, uint64_t key) {
    for (unsigned i = (unsigned)((key * 0x9e3779b97f4a7c15ULL) >> 55) % AGG_SS_N, k = 0; k < AGG_SS_N; k++, i = (i + 1) % AGG_SS_N) {
        if (t[i].calls && t[i].key == key) return &t[i];
        if (!t[i].calls) { t[i].key = key; return &t[i]; }
    }
    return NULL;
}
static uint8_t *agg_ss_rh(void) { return *(uint8_t **)(*(uint8_t **)(uintptr_t)0x8587118ULL + 0xe8); }
static void agg_ss_dump(const char *tag, struct agg_ss_ent *t, uint64_t frames) {
    for (unsigned r = 0; r < 14; r++) {
        int best = -1;
        for (unsigned i = 0; i < AGG_SS_N; i++) if (t[i].calls && (best < 0 || t[i].objs > t[best].objs)) best = (int)i;
        if (best < 0) break;
        struct agg_ss_ent *e = &t[best];
        printf("AGG_SELSTAT %s key=%016llx calls/q=%.1f walks/q=%.1f objs/q=%.0f\n", tag, (unsigned long long)e->key,
               (double)e->calls / frames, (double)e->walks / frames, (double)e->objs / frames);
        e->calls = 0;
    }
    memset(t, 0, sizeof(struct agg_ss_ent) * AGG_SS_N);
}
static void agg_ss_tick(void) {
    uint64_t f = xx_gl.total_frames;
    if (f == agg_ss_lastf) return;
    agg_ss_lastf = f;
    if (f - agg_ss_frame0 >= 120) {
        uint64_t tot_s = 0, tot_a = 0;
        for (unsigned i = 0; i < AGG_SS_N; i++) tot_s += agg_ss_sel[i].objs, tot_a += agg_ss_alt[i].objs;
        printf("AGG_SELSTAT frame=%llu frames=%llu rh=%p sel_objs/q=%.0f alt_objs/q=%.0f\n", (unsigned long long)f,
               (unsigned long long)(f - agg_ss_frame0), (void *)agg_ss_rh(), (double)tot_s / (f - agg_ss_frame0),
               (double)tot_a / (f - agg_ss_frame0));
        agg_ss_dump("sel", agg_ss_sel, f - agg_ss_frame0);
        agg_ss_dump("alt", agg_ss_alt, f - agg_ss_frame0);
        agg_ss_frame0 = f;
        agg_ss_verbose_types = 1;
    }
}
/* chave sel: chamador(32) | oi(16); walks = chamadas que refazem a seleção; objs = objetos percorridos nelas */
__attribute__((used)) void agg_ss_sel_hit(uint64_t oi16, uint64_t caller) {
    agg_ss_tick();
    uint8_t *rh = agg_ss_rh();
    int16_t oi = (int16_t)oi16;
    uint32_t stamp = *(uint32_t *)(rh + 0x17c);
    uint8_t *oil = *(uint8_t **)(rh + 0x60);
    uint64_t walk = 0;
    int nt = 0;
    if (oi >= 0) {
        uint8_t *e = oil + (int64_t)oi * 128;
        if (*(uint32_t *)(e + 8) != stamp && !(*(uint32_t *)(rh + 0x1cb0) == stamp && *(uint16_t *)(rh + 0x1cb4) == (uint16_t)oi))
            walk = (uint64_t)*(int32_t *)(e + 0x1c), nt = 1;
    } else if ((uint16_t)oi != 0xffff) {
        uint8_t *g = *(uint8_t **)(rh + 0xd0) + ((uint16_t)oi & 0x7fff);
        for (int k = 0; k < 256; k++) {
            int16_t t = *(int16_t *)(g + 0x1c + 4 * k);
            if (t < 0) break;
            uint8_t *e = oil + (int64_t)t * 128;
            if (*(uint32_t *)(e + 8) != stamp) walk += (uint64_t)*(int32_t *)(e + 0x1c), nt++;
        }
    }
    struct agg_ss_ent *s = agg_ss_get(agg_ss_sel, ((caller & 0xffffffffULL) << 16) | (uint16_t)oi);
    if (s) { s->calls++; s->walks += nt ? 1 : 0; s->objs += walk; }
}
/* chave alt: oi(16) | índice(16) | comparação(8) | valor(24, 7fffff = não constante); objs = nº de objetos do oi (teto do laço) */
__attribute__((used)) void agg_ss_alt_hit(uint8_t *p, uint64_t unused) {
    (void)unused;
    agg_ss_tick();
    uint8_t *rh = agg_ss_rh();
    int16_t oi = *(int16_t *)(p + 8), idx = *(int16_t *)(p + 0x14);
    uint8_t *q = p + 0x10 + *(int16_t *)(p + 0x10);
    uint32_t kind = *(uint32_t *)(q + 6);
    int16_t cmp = *(int16_t *)(q + 4);
    int32_t val = kind == 0xffff ? *(int32_t *)(q + 0xc) : 0x7fffff;
    uint64_t n = 0, has = 0;
    uint8_t *oil = *(uint8_t **)(rh + 0x60), *objl = *(uint8_t **)(rh + 0x1c88);
    int16_t types[64];
    int nt = 0;
    if (oi >= 0) types[nt++] = oi;
    else if ((uint16_t)oi != 0xffff) {
        uint8_t *g = *(uint8_t **)(rh + 0xd0) + ((uint16_t)oi & 0x7fff);
        for (int k = 0; k < 64; k++) { int16_t t = *(int16_t *)(g + 0x1c + 4 * k); if (t < 0) break; types[nt++] = t; }
    }
    /* walks = objetos que TÊM o valor alterável idx (os demais caem no valor padrão 0); objs = todos os objetos do oi/grupo */
    for (int k = 0; k < nt; k++) {
        uint8_t *e = oil + (int64_t)types[k] * 128;
        n += (uint64_t)*(int32_t *)(e + 0x1c);
        int th = 0, tm = 0;
        for (int16_t num = *(int16_t *)(e + 0x12), w = 0; num >= 0 && w < 4096; w++) {
            uint8_t *o = *(uint8_t **)(objl + (int64_t)num * 16);
            if (!o) break;
            int32_t off = *(int32_t *)(o + 0x98);
            if (off && *(int32_t *)(o + off + 8) > idx) {
                has++, th++;
                uint8_t *v = *(uint8_t **)(o + off) + (int64_t)idx * 16;
                int32_t ty = *(int32_t *)v;
                if ((ty == 0 && *(int32_t *)(v + 8) == val) || (ty == 2 && *(double *)(v + 8) == (double)val)) tm++;
            }
            num = *(int16_t *)(o + 0x1e);
        }
        if (agg_ss_verbose_types && (uint16_t)oi & 0x8000)
            printf("AGG_SELSTAT grp %04x idx=%d cmp=%d val=%d tipo %d (oi %d) n=%d tem=%d igual=%d\n", (uint16_t)oi, idx, cmp, val,
                   types[k], *(int16_t *)e, *(int32_t *)(e + 0x1c), th, tm);
    }
    if ((uint16_t)oi & 0x8000) agg_ss_verbose_types = 0;
    struct agg_ss_ent *s = agg_ss_get(agg_ss_alt, ((uint64_t)(uint16_t)oi << 48) | ((uint64_t)(uint16_t)idx << 32) |
                                                  ((uint64_t)(cmp & 0xff) << 24) | ((uint32_t)val & 0xffffff));
    if (s) { s->calls++; s->objs += n; s->walks += has; }
}
/* Ponte: o trampolim fez stp x29,x30 antes do blr, então [sp+8] é o LR original (chamador). Preserva x0–x15, x18. */
#define AGG_SS_STUB(name, fn)                                                                                              \
    __asm__(".text\n.p2align 4\n.globl " #name "\n" #name ":\n"                                                             \
            " ldr x17, [sp, #8]\n sub sp, sp, #160\n stp x0, x1, [sp]\n stp x2, x3, [sp, #16]\n stp x4, x5, [sp, #32]\n"     \
            " stp x6, x7, [sp, #48]\n stp x8, x9, [sp, #64]\n stp x10, x11, [sp, #80]\n stp x12, x13, [sp, #96]\n"          \
            " stp x14, x15, [sp, #112]\n stp x18, x30, [sp, #128]\n mov x1, x17\n bl " #fn "\n"                             \
            " ldp x0, x1, [sp]\n ldp x2, x3, [sp, #16]\n ldp x4, x5, [sp, #32]\n ldp x6, x7, [sp, #48]\n"                   \
            " ldp x8, x9, [sp, #64]\n ldp x10, x11, [sp, #80]\n ldp x12, x13, [sp, #96]\n ldp x14, x15, [sp, #112]\n"       \
            " ldp x18, x30, [sp, #128]\n add sp, sp, #160\n ret\n");
AGG_SS_STUB(agg_ss_sel_stub, agg_ss_sel_hit)
AGG_SS_STUB(agg_ss_alt_stub, agg_ss_alt_hit)
extern void agg_ss_sel_stub(void), agg_ss_alt_stub(void);
static void agg_selstat_install(void) {
    const char *e = getenv("AGG_SELSTAT");
    if (!e || !strtoul(e, NULL, 0)) return;
    uint32_t *page = NULL;
    for (uint64_t a = 0x1000000ULL; a < 0x10000000ULL && !page; a += 0x10000ULL) {
        if (a >= 0x8000000ULL && a < 0x8800000ULL) continue; /* imagem do main */
        void *p = mmap((void *)(uintptr_t)a, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p == (void *)(uintptr_t)a) page = p;
        else if (p != MAP_FAILED) munmap(p, 4096);
    }
    if (!page) { printf("AGG_SELSTAT skip: sem página perto do texto\n"); return; }
    struct { uint64_t site; uint32_t expect; void *stub; } h[2] = {
        {0x8161570ULL, 0xb900003fU, (void *)agg_ss_sel_stub}, /* str wzr, [x1] */
        {0x813b450ULL, 0xfc1b0fe8U, (void *)agg_ss_alt_stub}, /* str d8, [sp, #-0x50]! */
    };
    for (unsigned k = 0; k < 2; k++) {
        uint32_t *site = (uint32_t *)(uintptr_t)h[k].site, *t = page + 16 * k;
        uint64_t tb = (uint64_t)(uintptr_t)t;
        if (site[0] != h[k].expect) stop("AGG_SELSTAT_OPCODE_MISMATCH", h[k].site, site[0], 24);
        t[0] = 0xa9bf7bfdU;                              /* stp x29, x30, [sp, #-16]! */
        t[1] = 0x580000b0U;                              /* ldr x16, t+24 */
        t[2] = 0xd63f0200U;                              /* blr x16 */
        t[3] = 0xa8c17bfdU;                              /* ldp x29, x30, [sp], #16 */
        t[4] = h[k].expect;                              /* instrução original (sem endereço relativo ao PC) */
        t[5] = agg_pf_branch(tb + 20, h[k].site + 4);
        uint64_t addr = (uint64_t)(uintptr_t)h[k].stub;
        memcpy(&t[6], &addr, 8);
    }
    __builtin___clear_cache((char *)page, (char *)(page + 32));
    if (mprotect(page, 4096, PROT_READ | PROT_EXEC)) stop("AGG_SELSTAT_MPROTECT_RX", (uint64_t)(uintptr_t)page, errno, 21);
    for (unsigned k = 0; k < 2; k++) {
        uint32_t *site = (uint32_t *)(uintptr_t)h[k].site;
        void *sp = (void *)(uintptr_t)(h[k].site & ~4095ULL);
        if (mprotect(sp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_SELSTAT_MPROTECT_RW", h[k].site, errno, 21);
        site[0] = agg_pf_branch(h[k].site, (uint64_t)(uintptr_t)(page + 16 * k));
        __builtin___clear_cache((char *)site, (char *)(site + 1));
        if (mprotect(sp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_SELSTAT_MPROTECT_RX", h[k].site, errno, 21);
    }
    printf("AGG_SELSTAT on page=%p\n", (void *)page);
}

#include "agg_evfast.h"

static void agg_after_hooks(void) {
    printf("AGG_READY glew-pointers=%u\n", (unsigned)AGG_GLEW_COUNT);
    agg_prefetch_install();
    agg_colfilt_install();
    agg_selstat_install();
    agg_evfast_install();
}

static void (*agg_eglGetProcAddress(const char *procname))(void) {
    if (!procname) return NULL;
    agg_glew_prefill();
    if (!strcmp(procname, "glClipControl")) return (void (*)(void))agg_glClipControl;
    if (!strcmp(procname, "glGetString")) return (void (*)(void))agg_glGetString;
    if (!strcmp(procname, "glGetIntegerv")) return (void (*)(void))agg_glGetIntegerv;
    if (!strcmp(procname, "glGetStringi")) return (void (*)(void))agg_glGetStringi;
    if (!strcmp(procname, "glTexParameteri")) return (void (*)(void))agg_glTexParameteri;
    if (!strcmp(procname, "glDrawArrays")) return (void (*)(void))agg_glDrawArrays;
    if (!strcmp(procname, "eglSwapInterval")) return (void (*)(void))agg_eglSwapInterval;
    if (!strcmp(procname, "glDeleteTextures")) return (void (*)(void))agg_glDeleteTextures;
    if (!strcmp(procname, "glGenTextures")) return (void (*)(void))agg_glGenTextures;
    void (*fn)(void) = agg_gm_gpa(procname);
    if (fn) return fn;
    fn = shim_eglGetProcAddress(procname);
    if (fn) return fn;
    pthread_mutex_lock(&agg_null_lock);
    for (unsigned i = 0; i < agg_null_used; i++)
        if (!strcmp(agg_null_names[i], procname)) { pthread_mutex_unlock(&agg_null_lock); return agg_nullfns[i]; }
    if (agg_null_used >= AGG_NULLFN_COUNT) { pthread_mutex_unlock(&agg_null_lock); return NULL; }
    unsigned i = agg_null_used++;
    agg_null_names[i] = strdup(procname);
    pthread_mutex_unlock(&agg_null_lock);
    return agg_nullfns[i];
}

#endif
