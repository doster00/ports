/* Crypt Custodian: entradas do opengl.nss que o 20XX não usava. Incluído no xx_gles.h antes do xx_entries.h.
 * O runner GameMaker do Switch usa o caminho GLES: pede todo gl* ao eglGetProcAddress e não precisa de GL desktop. */
#ifndef CC_SHIMS_H
#define CC_SHIMS_H

/* O contexto é do host (SDL/EGL do xx_gles.h); liberar a thread do guest não deve derrubá-lo. */
static EGLBoolean shim_eglReleaseThread(void) { return EGL_TRUE; }
static void shim_glCullFace(GLenum mode) { glCullFace(mode); }
static void shim_glFrontFace(GLenum mode) { glFrontFace(mode); }
static GLboolean shim_glIsTexture(GLuint texture) { return glIsTexture(texture); }

/* O jogo pede eglSwapInterval pelo GPA; o intervalo do host fica com o port. */
static EGLBoolean agg_eglSwapInterval(EGLDisplay dpy, EGLint interval) {
    (void)dpy;
    static EGLint last = -12345;
    if (interval != last) { last = interval; printf("CC_SWAP_INTERVAL guest=%d\n", interval); }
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
        printf("CC_GL_NULL_CALL %s\n", agg_null_names[i] ? agg_null_names[i] : "?");
    }
}

/* Chamado pelo loader depois dos ganchos, antes da 1.ª instrução do jogo. */
/* nv::GetGraphicsMemoryInfo(MemoryInfo*): sem driver NVIDIA, responde como o SDK com o gráfico não iniciado
 * (memset de 64 bytes). */
static void cc_nv_GetGraphicsMemoryInfo(void *info) {
    static unsigned n;
    if (n < 3) { n++; printf("CC_NV_MEMINFO zeros\n"); }
    if (info) memset(info, 0, 64);
}

static void cc_nv_DumpGraphicsMemoryInfo(void) {}

#include <execinfo.h>
/* Diagnóstico: abort do host (ex.: heap do glibc corrompida) imprime os endereços do host (binário sem PIE:
 * resolver com addr2line -e build/bin/cryptcustodian-nx). */
static void cc_abort_handler(int sig) {
    void *fr[48];
    int n = backtrace(fr, 48);
    char line[64];
    int k = snprintf(line, sizeof line, "CC_HOST_ABORT sig=%d frames=%d\n", sig, n);
    write(1, line, (size_t)k);
    for (int i = 0; i < n; i++) {
        k = snprintf(line, sizeof line, "CC_HOST_FRAME %d %p\n", i, fr[i]);
        write(1, line, (size_t)k);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}
/* CC_DRAWSKIP=N: desenha a sala em 1 de cada N+1 quadros (lógica em todos). O Draw do runner (0xa015560) chama o
 * desenho da sala em 0xa0155c8 (bl 0x9fdc610, ~49% do quadro no R36S por perf -g); essa chamada passa a ir a um
 * trampolim numa página própria em 0x7ff0000. cc_ds = {contador, período, quadro pulado}; o swap do host não
 * apresenta quando cc_ds[2]=1. Registro: experiments/2026-12-02-r36s-drawskip.md. */
#include <sys/mman.h>
/* cc_ds[4] é declarado pelo build.py, antes do swap. */
static void cc_install_drawskip(void) {
    const char *e = getenv("CC_DRAWSKIP");
    int n = e ? atoi(e) : 0;
    if (n <= 0) return;
    uint32_t *site = (uint32_t *)0xa0155c8ULL;
    if (*site != 0x97ff1c12u) { printf("CC_DRAWSKIP recusado (bytes inesperados %08x)\n", *site); return; }
    cc_ds[1] = (uint32_t)n + 1;
    long pg = sysconf(_SC_PAGESIZE);
    /* A folga do fim do main.text é usada pelos stubs de TLS do loader: o trampolim vai numa página própria logo
     * abaixo da imagem (0x8000000), ao alcance de um bl (±128 MB). */
    uint32_t *t = mmap((void *)(0x8000000ULL - 0x10000), pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | 0x100000 /* MAP_FIXED_NOREPLACE */, -1, 0);
    if (t == MAP_FAILED || (uintptr_t)t != 0x8000000ULL - 0x10000) { printf("CC_DRAWSKIP sem página para o trampolim\n"); return; }
    uintptr_t a0 = (uintptr_t)site & ~(uintptr_t)(pg - 1);
    if (mprotect((void *)a0, pg, PROT_READ | PROT_WRITE | PROT_EXEC)) { printf("CC_DRAWSKIP mprotect falhou\n"); return; }
    uint32_t c[16] = {
        0x580001d0, /* 00 ldr x16, [pc+0x38] (=&cc_ds) */
        0xb9400211, /* 04 ldr w17,[x16] */
        0x11000631, /* 08 add w17,w17,#1 */
        0xb9400609, /* 0c ldr w9,[x16,#4] */
        0x6b09023f, /* 10 cmp w17,w9 */
        0x540000c2, /* 14 b.hs 0x2c */
        0xb9000211, /* 18 str w17,[x16] */
        0x52800029, /* 1c mov w9,#1 */
        0xb9000a09, /* 20 str w9,[x16,#8] */
        0xd65f03c0, /* 24 ret (pula o desenho) */
        0xd503201f, /* 28 nop */
        0xb900021f, /* 2c str wzr,[x16] */
        0xb9000a1f, /* 30 str wzr,[x16,#8] */
        0,          /* 34 b 0x9fdc610 (lr continua apontando para 0xa0155cc) */
        0, 0,       /* 38 .quad &cc_ds */
    };
    c[13] = 0x14000000u | ((uint32_t)(((int64_t)0x9fdc610 - (int64_t)((uintptr_t)t + 0x34)) >> 2) & 0x3ffffff);
    uint64_t p = (uint64_t)(uintptr_t)cc_ds; c[14] = (uint32_t)p; c[15] = (uint32_t)(p >> 32);
    memcpy(t, c, sizeof c);
    *site = 0x94000000u | ((uint32_t)(((int64_t)(uintptr_t)t - (int64_t)(uintptr_t)site) >> 2) & 0x3ffffff);
    __builtin___clear_cache((char *)t, (char *)t + sizeof c);
    __builtin___clear_cache((char *)site, (char *)site + 4);
    mprotect((void *)a0, pg, PROT_READ | PROT_EXEC); mprotect(t, pg, PROT_READ | PROT_EXEC);
    printf("CC_DRAWSKIP %d (desenha 1 de %u)\n", n, cc_ds[1]);
}
static void agg_after_hooks(void) {
    signal(SIGABRT, cc_abort_handler);
    cc_install_drawskip();
    printf("CC_READY\n");
}

static void (*agg_eglGetProcAddress(const char *procname))(void) {
    if (!procname) return NULL;
    {   static unsigned n;
        if (n < 400) { n++; printf("CC_GPA %s\n", procname); }
    }
    if (!strcmp(procname, "eglSwapInterval")) return (void (*)(void))agg_eglSwapInterval;
    {   void *ff = um_ff_gpa(procname); if (ff) return (void (*)(void))ff; }
    void (*fn)(void) = shim_eglGetProcAddress(procname);
    if (fn) return fn;
    /* Diferente do GLEW do Aggelos, o GameMaker confere o ponteiro: ausente = NULL (CC_GPA_NULLSTUB=1 devolve stub). */
    printf("CC_GPA_MISSING %s\n", procname);
    {   const char *e = getenv("CC_GPA_NULLSTUB"); if (!e || strcmp(e, "1")) return NULL; }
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
