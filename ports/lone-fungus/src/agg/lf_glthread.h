/* Thread de GL: as funções GL do jogo viram comandos numa fila (1 produtor = thread do jogo, 1 consumidor = dona do contexto). No R36S o driver
 * Mali + shims custam ~28% da thread do jogo; aqui vão para outro núcleo. Funções com retorno ou ponteiro de tamanho desconhecido são síncronas.
 * No máximo um quadro na frente. LF_GLTHREAD=0 desliga. */
#ifndef LF_GLTHREAD_H
#define LF_GLTHREAD_H
#include <linux/futex.h>
#include <stdatomic.h>
#define LFG_N (1u << 18) /* palavras de 32 bits (1 MB) */
enum { LFG_C, LFG_W, LFG_D, LFG_X };              /* compacto, largo (8x64 + 4 flutuantes crus), com dados, especial */
enum { LFG_WRAP, LFG_SYNC, LFG_SWAP };
#define LFG_H(i, ni, nf, k, d) ((uint32_t)(i) | (uint32_t)(ni) << 12 | (uint32_t)(nf) << 16 | (uint32_t)(k) << 19 | (uint32_t)(d) << 21)
struct lfg_fn { void *f; uint8_t cls, ni, nf, esp; const char *nome; };
struct lfg_sync { void *f; uint64_t x[8], s[8], d[4], r; _Atomic uint32_t pronto; };
static struct {
    uint32_t *b; uint64_t w, pubw; int on; pthread_t dono, th; uint32_t vao, act, quadros;
    _Alignas(64) _Atomic uint64_t pub; _Alignas(64) _Atomic uint64_t rd; _Alignas(64) _Atomic uint32_t dorme; _Atomic uint32_t feitos;
    uint64_t nsync, espera;
} lfg = {.on = -1};
static struct lfg_fn lfg_f[3300]; static unsigned lfg_nf;
static long lfg_futex(_Atomic uint32_t *a, int op, uint32_t v) { return syscall(SYS_futex, a, op | FUTEX_PRIVATE_FLAG, v, NULL, NULL, 0); }
typedef uint64_t (*lfg_any)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double,
                            uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef void (*lfg_reg)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double);
static inline double lfg_raw(uint64_t v) { double d; memcpy(&d, &v, 8); return d; }
static volatile uint32_t lfg_fase; static void *volatile lfg_fnat;
static void lfg_run_sync(struct lfg_sync *s) {
    s->r = ((lfg_any)s->f)(s->x[0], s->x[1], s->x[2], s->x[3], s->x[4], s->x[5], s->x[6], s->x[7], lfg_raw(s->d[0]), lfg_raw(s->d[1]), lfg_raw(s->d[2]), lfg_raw(s->d[3]),
                           s->s[0], s->s[1], s->s[2], s->s[3], s->s[4], s->s[5], s->s[6], s->s[7]);
}
static void *lfg_main(void *u) {
    /* O kernel 4.4 acorda o consumidor no núcleo de quem o chamou; o jogo mora no núcleo 0, a GL fica nos outros. */
    cpu_set_t m; CPU_ZERO(&m); for (int i = 1; i < (int)sysconf(_SC_NPROCESSORS_CONF); i++) CPU_SET(i, &m); if (CPU_COUNT(&m)) sched_setaffinity(0, sizeof m, &m);
    (void)u; uint64_t r = 0; pthread_setname_np(pthread_self(), "lf-gl");
    for (;;) {
        uint64_t e = atomic_load_explicit(&lfg.pub, memory_order_acquire);
        if (r == e) {
            for (int i = 0; i < 400 && r == e; i++) { __asm__ volatile("yield"); e = atomic_load_explicit(&lfg.pub, memory_order_acquire); }
            if (r == e) { atomic_store(&lfg.dorme, 1); atomic_thread_fence(memory_order_seq_cst); e = atomic_load(&lfg.pub); if (r == e) { lfg_fase = 3; lfg_futex(&lfg.dorme, FUTEX_WAIT, 1); lfg_fase = 4; } atomic_store(&lfg.dorme, 0); continue; }
        }
        while (r != e) {
            const uint32_t *p = lfg.b + (r & (LFG_N - 1)); uint32_t h = p[0]; unsigned ni = h >> 12 & 15, nf = h >> 16 & 7, k = h >> 19 & 3, nd = h >> 21;
            if (k == LFG_X) {
                unsigned q = h & 4095;
                if (q == LFG_WRAP) { r = (r | (LFG_N - 1)) + 1; }
                else if (q == LFG_SYNC) { struct lfg_sync *s; memcpy(&s, p + 1, 8); r += 3; lfg_fnat = s->f; lfg_fase = 1; lfg_run_sync(s); lfg_fase = 2; atomic_store(&s->pronto, 1); lfg_futex(&s->pronto, FUTEX_WAKE, 1); }
                else { shim_eglSwapBuffers(NULL, NULL); r += 1; atomic_fetch_add(&lfg.feitos, 1); lfg_futex(&lfg.feitos, FUTEX_WAKE, 1); }
            } else {
                uint64_t x[8] = {0}, d[4] = {0}; lfg_reg f = (lfg_reg)lfg_f[h & 4095].f; p++;
                if (k == LFG_W) { memcpy(x, p, 64); memcpy(d, p + 16, 32); r += 25; }
                else {
                    for (unsigned i = 0; i < ni; i++) x[i] = p[i];
                    p += ni; r += 1 + ni;
                    if (k == LFG_D) { x[nf] = (uint64_t)(uintptr_t)p; r += nd; } else { for (unsigned i = 0; i < nf; i++) d[i] = p[i]; r += nf; }
                }
                f(x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7], lfg_raw(d[0]), lfg_raw(d[1]), lfg_raw(d[2]), lfg_raw(d[3]));
            }
            atomic_store_explicit(&lfg.rd, r, memory_order_release);
        }
    }
    return NULL;
}
static void lfg_publica(void) {
    if (lfg.pubw == lfg.w) return;
    lfg.pubw = lfg.w; atomic_store(&lfg.pub, lfg.w); atomic_thread_fence(memory_order_seq_cst); /* sem a barreira o qemu perde o despertar */
    if (atomic_load(&lfg.dorme)) { atomic_store(&lfg.dorme, 0); lfg_futex(&lfg.dorme, FUTEX_WAKE, 1); }
}
static inline uint32_t *lfg_res(unsigned n) {
    uint32_t off = (uint32_t)lfg.w & (LFG_N - 1), total = off + n > LFG_N ? LFG_N - off + n : n;
    if (__builtin_expect(lfg.w + total - atomic_load_explicit(&lfg.rd, memory_order_acquire) > LFG_N, 0)) {
        lfg_publica(); while (lfg.w + total - atomic_load_explicit(&lfg.rd, memory_order_acquire) > LFG_N) usleep(100);
    }
    if (total != n) { lfg.b[off] = LFG_H(LFG_WRAP, 0, 0, LFG_X, 0); lfg.w += LFG_N - off; off = 0; }
    return lfg.b + off;
}
static inline void lfg_ok(unsigned n) { lfg.w += n; if (lfg.w - lfg.pubw > 1024) lfg_publica(); }
static uint64_t lfg_sync_call(struct lfg_sync *s) {
    atomic_store(&s->pronto, 0); uint32_t *p = lfg_res(3); p[0] = LFG_H(LFG_SYNC, 0, 0, LFG_X, 0); memcpy(p + 1, &s, 8); lfg.w += 3; lfg.nsync++; lfg_publica();
    for (int i = 0; i < 2000; i++) { if (atomic_load_explicit(&s->pronto, memory_order_acquire)) return s->r; __asm__ volatile("yield"); }
    while (!atomic_load(&s->pronto)) {
        struct timespec lim = {2, 0};
        if (syscall(SYS_futex, &s->pronto, FUTEX_WAIT | FUTEX_PRIVATE_FLAG, 0, &lim, NULL, 0) && errno == ETIMEDOUT) {
            static unsigned n; if (n++ < 20) { printf("LF_GLTHREAD_PRESA w=%llu pub=%llu rd=%llu dorme=%u fase=%u fn=%p pedida=%p\n", (unsigned long long)lfg.w, (unsigned long long)atomic_load(&lfg.pub), (unsigned long long)atomic_load(&lfg.rd), atomic_load(&lfg.dorme), lfg_fase, lfg_fnat, s->f); fflush(stdout); }
            atomic_store(&lfg.dorme, 0); lfg_futex(&lfg.dorme, FUTEX_WAKE, 1);
        }
    }
    return s->r;
}
#define LFG_MEU (pthread_equal(pthread_self(), lfg.dono))
enum { LFG_E_ACT = 1, LFG_E_GETI, LFG_E_LOC, LFG_E_LINK, LFG_E_UV, LFG_E_BD, LFG_E_BSD, LFG_E_VAO };
static struct { uint32_t prog, h; GLint loc; char nome[44]; } lfg_loc[2048];
static uint32_t lfg_hash(uint32_t p, const char *s) { uint32_t h = p * 0x9e3779b1u ^ 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
/* Entrada comum dos trampolins: x = x0..x7, q = q0..q3, pilha = argumentos na pilha. */
__attribute__((used)) static uint64_t lfg_grava(uint64_t i, uint64_t *x, uint64_t *q, uint64_t *pilha) {
    const struct lfg_fn *f = &lfg_f[i]; unsigned loc = 0, h = 0;
    if (LFG_MEU) switch (f->cls) {
    case LFG_C: {
        if (f->esp == LFG_E_ACT) lfg.act = (uint32_t)x[0];
        else if (f->esp == LFG_E_VAO) { if (lfg.vao == (uint32_t)x[0]) return 0; lfg.vao = (uint32_t)x[0]; }
        unsigned n = 1u + f->ni + f->nf; uint32_t *p = lfg_res(n); *p++ = LFG_H(i, f->ni, f->nf, LFG_C, 0);
        for (unsigned k = 0; k < f->ni; k++) *p++ = (uint32_t)x[k];
        for (unsigned k = 0; k < f->nf; k++) *p++ = (uint32_t)q[2 * k];
        lfg_ok(n); return 0; }
    case LFG_W: largo: {
        uint32_t *p = lfg_res(25); *p++ = LFG_H(i, 0, 0, LFG_W, 0); memcpy(p, x, 64); p += 16; for (int k = 0; k < 4; k++, p += 2) memcpy(p, &q[2 * k], 8);
        lfg_ok(25); return 0; }
    case LFG_D: {
        /* nf = posição do ponteiro; ni = quantos inteiros; esp = família do tamanho */
        uint64_t by = f->esp == LFG_E_BD ? x[1] : f->esp == LFG_E_BSD ? x[2] : (uint64_t)(uint32_t)x[1] * f->esp; const void *d = (const void *)(uintptr_t)x[f->nf];
        if (f->esp == LFG_E_BD && !d) goto largo;
        if (!d || by > 8000 || by & 3) break;
        unsigned nd = (unsigned)by / 4, n = 1u + f->ni + nd; uint32_t *p = lfg_res(n); *p++ = LFG_H(i, f->ni, f->nf, LFG_D, nd);
        for (unsigned k = 0; k < f->ni; k++) *p++ = (uint32_t)x[k];
        memcpy(p, d, by); lfg_ok(n); return 0; }
    default:
        if (f->esp == LFG_E_GETI && (uint32_t)x[0] == 0x84E0 && lfg.act) { *(GLint *)(uintptr_t)x[1] = (GLint)lfg.act; return 0; }
        if (f->esp == LFG_E_LINK) memset(lfg_loc, 0, sizeof lfg_loc);
        if (f->esp == LFG_E_LOC && strlen((const char *)(uintptr_t)x[1]) < 44) { const char *s = (const char *)(uintptr_t)x[1]; h = lfg_hash((uint32_t)x[0], s) | 1; loc = h >> 7 & 2047;
            if (lfg_loc[loc].h == h && lfg_loc[loc].prog == (uint32_t)x[0] && !strcmp(lfg_loc[loc].nome, s)) return (uint64_t)(uint32_t)lfg_loc[loc].loc; }
    }
    struct lfg_sync s; s.f = f->f; memcpy(s.x, x, 64); memcpy(s.s, pilha, 64); for (int k = 0; k < 4; k++) s.d[k] = q[2 * k];
    if (!LFG_MEU) { lfg_run_sync(&s); return s.r; } /* outra thread do jogo: como antes, na própria thread */
    if (f->esp == LFG_E_LINK || f->esp == LFG_E_VAO) lfg.vao = ~0u;
    lfg_sync_call(&s);
    if (h) { lfg_loc[loc].h = h; lfg_loc[loc].prog = (uint32_t)x[0]; lfg_loc[loc].loc = (GLint)s.r; strcpy(lfg_loc[loc].nome, (const char *)(uintptr_t)x[1]); }
    return s.r;
}
__asm__(".text\n.align 4\nlfg_comum:\n stp x29,x30,[sp,#-160]!\n mov x29,sp\n stp x0,x1,[sp,#16]\n stp x2,x3,[sp,#32]\n stp x4,x5,[sp,#48]\n stp x6,x7,[sp,#64]\n"
        " stp q0,q1,[sp,#80]\n stp q2,q3,[sp,#112]\n mov x0,x16\n add x1,sp,#16\n add x2,sp,#80\n add x3,sp,#160\n bl lfg_grava\n ldp x29,x30,[sp],#160\n ret\n");
extern char lfg_comum[];
/* As cinco quentes (~90% das chamadas), sem passar pelo trampolim. */
static unsigned lfg_i4f, lfg_im4, lfg_ida, lfg_itp;
static void lfg_Uniform4f(GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d) { uint32_t *p = lfg_res(6); p[0] = LFG_H(lfg_i4f, 1, 4, LFG_C, 0); p[1] = (uint32_t)l; float v[4] = {a, b, c, d}; memcpy(p + 2, v, 16); lfg_ok(6); }
static void lfg_UniformMatrix4fv(GLint l, GLsizei n, GLboolean t, const GLfloat *v) {
    if (n != 1) { uint64_t x[8] = {(uint32_t)l, (uint32_t)n, t, (uint64_t)(uintptr_t)v}, q[8] = {0}, s[8] = {0}; lfg_grava(lfg_im4, x, q, s); return; }
    uint32_t *p = lfg_res(20); p[0] = LFG_H(lfg_im4, 3, 3, LFG_D, 16); p[1] = (uint32_t)l; p[2] = 1; p[3] = t; memcpy(p + 4, v, 64); lfg_ok(20); }
static void lfg_DrawArrays(GLenum m, GLint a, GLsizei n) { uint32_t *p = lfg_res(4); p[0] = LFG_H(lfg_ida, 3, 0, LFG_C, 0); p[1] = m; p[2] = (uint32_t)a; p[3] = (uint32_t)n; lfg_ok(4); }
static void lfg_TexParameteri(GLenum t, GLenum k, GLint v) { uint32_t *p = lfg_res(4); p[0] = LFG_H(lfg_itp, 3, 0, LFG_C, 0); p[1] = t; p[2] = k; p[3] = (uint32_t)v; lfg_ok(4); }
static void lfg_inicia(void) {
    if (lfg.on >= 0) return;
    const char *e = getenv("LF_GLTHREAD"); lfg.on = 0; if (e && *e == '0') return;
    lfg.b = (uint32_t *)mmap(NULL, LFG_N * 4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (lfg.b == MAP_FAILED) return;
    lfg.dono = pthread_self(); lfg.vao = ~0u;
    { cpu_set_t m; CPU_ZERO(&m); CPU_SET(0, &m); sched_setaffinity(0, sizeof m, &m); }
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 4u << 20);
    if (xx_gl.use_sdl && xx_gl.sdl_win) SDL_GL_MakeCurrent(xx_gl.sdl_win, NULL); else eglMakeCurrent(xx_gl.egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (pthread_create(&lfg.th, &a, lfg_main, NULL)) { printf("LF_GLTHREAD falhou\n"); return; }
    lfg.on = 1; struct lfg_sync s = {.f = (void *)shim_eglMakeCurrent}; lfg_sync_call(&s);
    printf("LF_GLTHREAD on=1 contexto=%d\n", (int)s.r);
}
static EGLBoolean lfg_eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {
    lfg_inicia();
    if (lfg.on != 1 || !LFG_MEU) return shim_eglMakeCurrent(dpy, draw, read, ctx);
    struct lfg_sync s = {.f = (void *)shim_eglMakeCurrent, .x = {(uint64_t)(uintptr_t)dpy, (uint64_t)(uintptr_t)draw, (uint64_t)(uintptr_t)read, (uint64_t)(uintptr_t)ctx}};
    return (EGLBoolean)lfg_sync_call(&s);
}
static EGLBoolean lfg_eglWaitGL(void) { if (lfg.on != 1 || !LFG_MEU) return shim_eglWaitGL(); struct lfg_sync s = {.f = (void *)shim_eglWaitGL}; return (EGLBoolean)lfg_sync_call(&s); }
static EGLBoolean lfg_eglSwapBuffers(EGLDisplay d, EGLSurface f) {
    if (lfg.on != 1 || !LFG_MEU) return shim_eglSwapBuffers(d, f);
    uint32_t *p = lfg_res(1); p[0] = LFG_H(LFG_SWAP, 0, 0, LFG_X, 0); lfg.w++; lfg.quadros++; lfg_publica();
    uint32_t v; uint64_t t = lf_tick(); while (v = atomic_load(&lfg.feitos), lfg.quadros - v > 1) lfg_futex(&lfg.feitos, FUTEX_WAIT, v);
    lfg.espera += lf_tick() - t;
    static unsigned n; if (++n % 240 == 0) { printf("LF_GLTHREAD sinc/q=%.1f espera-ms/q=%.2f\n", lfg.nsync / 240.0, lfg.espera / 24000.0 / 240); lfg.nsync = lfg.espera = 0; }
    return EGL_TRUE;
}
static void (*lfg_wrap(const char *nome, void (*fn)(void)))(void) {
    static uint32_t *p; if (lfg.on != 1 || !fn || lfg_nf >= 3290) return fn;
    if (!strcmp(nome, "eglSwapBuffers")) return (void (*)(void))lfg_eglSwapBuffers;
    if (strncmp(nome, "gl", 2)) return fn;
    if (!p) { p = (uint32_t *)mmap(NULL, 3300 * 32, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) stop("LF_GLTHREAD_MMAP", 0, 0, 21); }
    static const struct { const char *n; uint8_t cls, ni, nf, esp; } T[] = {
        {"glActiveTexture", LFG_C, 1, 0, LFG_E_ACT}, {"glBindVertexArray", LFG_C, 1, 0, LFG_E_VAO}, {"glBindBuffer", LFG_C, 2}, {"glBindBufferBase", LFG_C, 3}, {"glBindFramebuffer", LFG_C, 2}, {"glBindRenderbuffer", LFG_C, 2},
        {"glBindTexture", LFG_C, 2}, {"glBlendFunc", LFG_C, 2}, {"glBlendFuncSeparate", LFG_C, 4}, {"glBlendEquation", LFG_C, 1}, {"glBlendEquationSeparate", LFG_C, 2}, {"glBlendColor", LFG_C, 0, 4},
        {"glClear", LFG_C, 1}, {"glClearColor", LFG_C, 0, 4}, {"glClearStencil", LFG_C, 1}, {"glClipControl", LFG_C, 2}, {"glColorMask", LFG_C, 4}, {"glCullFace", LFG_C, 1}, {"glDepthFunc", LFG_C, 1}, {"glDepthMask", LFG_C, 1},
        {"glDisable", LFG_C, 1}, {"glEnable", LFG_C, 1}, {"glDisableVertexAttribArray", LFG_C, 1}, {"glEnableVertexAttribArray", LFG_C, 1}, {"glDrawArrays", LFG_C, 3}, {"glFrontFace", LFG_C, 1}, {"glFlush", LFG_C, 0},
        {"glPixelStorei", LFG_C, 2}, {"glScissor", LFG_C, 4}, {"glViewport", LFG_C, 4}, {"glStencilFunc", LFG_C, 3}, {"glStencilMask", LFG_C, 1}, {"glStencilOp", LFG_C, 3}, {"glStencilOpSeparate", LFG_C, 4},
        {"glTexParameteri", LFG_C, 3}, {"glUseProgram", LFG_C, 1}, {"glUniform1i", LFG_C, 2}, {"glUniform2i", LFG_C, 3}, {"glUniform3i", LFG_C, 4}, {"glUniform4i", LFG_C, 5},
        {"glUniform1f", LFG_C, 1, 1}, {"glUniform2f", LFG_C, 1, 2}, {"glUniform3f", LFG_C, 1, 3}, {"glUniform4f", LFG_C, 1, 4}, {"glCopyTexSubImage2D", LFG_C, 8},
        {"glVertexAttribPointer", LFG_W}, {"glBindBufferRange", LFG_W},
        {"glUniform1fv", LFG_D, 3, 2, 4}, {"glUniform2fv", LFG_D, 3, 2, 8}, {"glUniform3fv", LFG_D, 3, 2, 12}, {"glUniform4fv", LFG_D, 3, 2, 16}, {"glUniformMatrix3fv", LFG_D, 3, 3, 36}, {"glUniformMatrix4fv", LFG_D, 3, 3, 64},
        {"glBufferData", LFG_D, 4, 2, LFG_E_BD}, {"glBufferSubData", LFG_D, 4, 3, LFG_E_BSD},
        {"glGetIntegerv", LFG_X, 0, 0, LFG_E_GETI}, {"glGetUniformLocation", LFG_X, 0, 0, LFG_E_LOC}, {"glLinkProgram", LFG_X, 0, 0, LFG_E_LINK}, {"glDeleteProgram", LFG_X, 0, 0, LFG_E_LINK}, {"glCreateProgram", LFG_X, 0, 0, LFG_E_LINK},
        {"glDeleteVertexArrays", LFG_X, 0, 0, LFG_E_VAO}};
    unsigned i = lfg_nf++; lfg_f[i] = (struct lfg_fn){(void *)fn, LFG_X, 0, 0, 0, NULL};
    for (unsigned k = 0; k < sizeof T / sizeof *T; k++) if (!strcmp(T[k].n, nome)) { lfg_f[i].cls = T[k].cls; lfg_f[i].ni = T[k].ni; lfg_f[i].nf = T[k].nf; lfg_f[i].esp = T[k].esp; break; }
    if (!strcmp(nome, "glUniform4f")) { lfg_i4f = i; return (void (*)(void))lfg_Uniform4f; }
    if (!strcmp(nome, "glUniformMatrix4fv")) { lfg_im4 = i; return (void (*)(void))lfg_UniformMatrix4fv; }
    if (!strcmp(nome, "glDrawArrays")) { lfg_ida = i; return (void (*)(void))lfg_DrawArrays; }
    if (!strcmp(nome, "glTexParameteri")) { lfg_itp = i; return (void (*)(void))lfg_TexParameteri; }
    uint32_t *t = p + 8 * i; uint64_t c = (uint64_t)(uintptr_t)lfg_comum;
    t[0] = 0xd2800010U | i << 5; t[1] = 0x58000000U | 3 << 5 | 17; t[2] = 0xd61f0220U; t[3] = 0; memcpy(t + 4, &c, 8); /* mov x16,#i; ldr x17,[t+4]; br x17 */
    __builtin___clear_cache((char *)t, (char *)(t + 8));
    return (void (*)(void))t;
}
#endif
