/* Diagnóstico: LF_GLTRACE=<segundos | nome da função que dispara> grava em gltrace.txt todas as chamadas GL do jogo em dois quadros (nome, x0..x4, s0..s3). */
#ifndef LF_GLTRACE_H
#define LF_GLTRACE_H
static int lf_glt_on; static uint64_t lf_glt_at; static const char *lf_glt_gat; static FILE *lf_glt_f; static const char *lf_glt_nome[3200]; static unsigned lf_glt_n;
__attribute__((used)) static void lf_glt_log(uint64_t i, uint64_t *x, float *q) {
    static int st; uint64_t f = xx_gl.total_frames;
    static uint64_t t0; if (st == 2) return;
    if (!st && lf_glt_gat) { if (strcmp(lf_glt_nome[i], lf_glt_gat)) return; lf_glt_gat = NULL; lf_glt_at = f; st = 3; }
    if (!st) { uint64_t t = xx_now_ns(); if (!t0) t0 = t; if (t - t0 < lf_glt_at * 1000000000ull) return; lf_glt_at = f + 1; st = 3; }
    if (f < lf_glt_at) return;
    if (f >= lf_glt_at + 2) { if (lf_glt_f) fclose(lf_glt_f); lf_glt_f = NULL; st = 2; return; }
    if (st == 3) { lf_glt_f = fopen("gltrace.txt", "w"); st = 1; }
    if (!lf_glt_f) return;
    fprintf(lf_glt_f, "%llu %s %llx %llx %llx %llx %llx %g %g %g %g", (unsigned long long)f, lf_glt_nome[i], (unsigned long long)x[0], (unsigned long long)x[1], (unsigned long long)x[2], (unsigned long long)x[3], (unsigned long long)x[4], q[0], q[4], q[8], q[12]);
    if (!strncmp(lf_glt_nome[i], "glUniformMatrix4fv", 18)) { float *m = (float *)x[3]; for (int k = 0; k < 16; k++) fprintf(lf_glt_f, " %g", m[k]); }
    fputc('\n', lf_glt_f);
}
__asm__(".text\n.align 4\nlf_glt_common:\n stp x29,x30,[sp,#-224]!\n stp x0,x1,[sp,#16]\n stp x2,x3,[sp,#32]\n stp x4,x5,[sp,#48]\n stp x6,x7,[sp,#64]\n stp x8,x17,[sp,#80]\n"
        " stp q0,q1,[sp,#96]\n stp q2,q3,[sp,#128]\n mov x0,x16\n add x1,sp,#16\n add x2,sp,#96\n bl lf_glt_log\n"
        " ldp q0,q1,[sp,#96]\n ldp q2,q3,[sp,#128]\n ldp x0,x1,[sp,#16]\n ldp x2,x3,[sp,#32]\n ldp x4,x5,[sp,#48]\n ldp x6,x7,[sp,#64]\n ldp x8,x17,[sp,#80]\n ldp x29,x30,[sp],#224\n br x17\n");
extern char lf_glt_common[];
static void (*lf_glt_wrap(const char *nome, void (*fn)(void)))(void) {
    static int v = -1; static uint32_t *p;
    if (v < 0) { const char *e = getenv("LF_GLTRACE"); v = e && *e; if (v) { lf_glt_at = strtoull(e, NULL, 10); if (*e > '9') lf_glt_gat = e; p = (uint32_t *)mmap(NULL, 3200 * 40, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) v = 0; } }
    if (!v || !fn || lf_glt_n >= 3200) return fn;
    uint32_t *t = p + lf_glt_n * 10; uint64_t i = lf_glt_n++, c = (uint64_t)(uintptr_t)lf_glt_common, f = (uint64_t)(uintptr_t)fn;
    lf_glt_nome[i] = strdup(nome);
    t[0] = 0xd2800010U | (uint32_t)i << 5; t[1] = 0x58000000U | 3 << 5 | 17; /* mov x16,#i; ldr x17,[pc+12]=t[4] */
    t[2] = 0x58000000U | 4 << 5 | 15; t[3] = 0xd61f01e0U; memcpy(t + 4, &f, 8); memcpy(t + 6, &c, 8); /* ldr x15,[pc+16]=t[6]; br x15 */
    __builtin___clear_cache((char *)t, (char *)(t + 10));
    return (void (*)(void))t;
}
#endif
