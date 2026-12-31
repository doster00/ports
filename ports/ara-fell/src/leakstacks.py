#!/usr/bin/env python3
"""Copia do runtime com UA_MEM_LEDGER=2 dizendo QUEM pede os blocos pequenos que ficam vivos. uso: leakstacks.py <memledger.c>
Cada bloco novo de libunity ganha a assinatura das chamadas acima (varre a pilha: enderecos no codigo de libunity precedidos de BL).
No censo: '[leak] <vivos> blocos, <bytes>: +off +off ...' das assinaturas criadas desde o censo anterior."""
import sys
p=sys.argv[1]; s=open(p).read()
def rep(a,b):
    global s; assert s.count(a)==1,(s.count(a),a); s=s.replace(a,b)
rep('static void mtrack(void *p, void *ret)\n{','''enum { NSIG = 16384, SD = 10 };
struct sig { unsigned h; unsigned a[SD]; int live; long long bytes; int prev; };
static struct sig *g_sig; static unsigned short *g_sidx; static uintptr_t g_t0, g_t1;
static void text_range(void)
{
    FILE *f = fopen("/proc/self/maps", "r"); char l[512];
    while (f && fgets(l, sizeof l, f)) { unsigned long a, b; char pr[8];
        if (strstr(l, "libunity.so") && sscanf(l, "%lx-%lx %7s", &a, &b, pr) == 3 && pr[2] == 'x') { if (!g_t0 || a < g_t0) g_t0 = a; if (b > g_t1) g_t1 = b; } }
    if (f) fclose(f);
}
static int is_ret(uintptr_t a)
{
    if (a < g_t0 + 8 || a >= g_t1) return 0;
    if (a & 1) { const unsigned short *q = (const unsigned short *)(a - 1); return ((q[-2] & 0xF800) == 0xF000 && (q[-1] & 0xC000) == 0xC000) || (q[-1] & 0xFF87) == 0x4780; }
    if (a & 3) return 0;
    unsigned w = ((const unsigned *)a)[-1]; return (w & 0x0F000000) == 0x0B000000 || (w & 0x0FFFFFF0) == 0x012FFF30;
}
static __attribute__((noinline)) int sig_of(uintptr_t sp, void *ret)   // (under g_mmu)
{
    static int tick; if (!g_t0 && (tick++ & 255) == 0) text_range();
    if (!g_t0 || !g_sig || (uintptr_t)ret < g_t0 || (uintptr_t)ret >= g_t1) return 0;
    unsigned a[SD] = { 0 }; int n = 0; a[n++] = (uintptr_t)ret; unsigned h = a[0] * 31;
    for (int i = 0; i < 360 && n < SD; i++) { uintptr_t v = ((uintptr_t *)sp)[i]; if (v != a[n - 1] && is_ret(v)) { a[n++] = v; if (n <= 6) h = (h ^ v) * 16777619u; } }
    if (!h) h = 1;
    for (unsigned k = h % NSIG, t = 0; t < 64; t++, k = (k + 1) % NSIG) { if (!k) continue;
        if (g_sig[k].h == h) return k;
        if (!g_sig[k].h) { g_sig[k].h = h; memcpy(g_sig[k].a, a, sizeof a); return k; } }
    return 0;
}
static void sig_report(void)
{
    fprintf(stderr, "[leak] libunity codigo %lx-%lx\\n", (long)g_t0, (long)g_t1);
    for (int r = 0; r < 24; r++) { int b = 0; for (int k = 1; k < NSIG; k++) if (g_sig[k].live - g_sig[k].prev > (b ? g_sig[b].live - g_sig[b].prev : 50)) b = k;
        if (!b) break; fprintf(stderr, "[leak] +%d blocos (vivos %d, %lld bytes):", g_sig[b].live - g_sig[b].prev, g_sig[b].live, g_sig[b].bytes);
        for (int i = 0; i < SD && g_sig[b].a[i]; i++) fprintf(stderr, " %lx", (long)(g_sig[b].a[i] - g_t0)); fputc('\\n', stderr); g_sig[b].prev = g_sig[b].live; }
    for (int k = 1; k < NSIG; k++) g_sig[k].prev = g_sig[k].live;
}
static void mtrack(void *p, void *ret)
{''')
rep('''    g_mlive[m] += n; g_mcount[m]++;
''','''    g_mlive[m] += n; g_mcount[m]++;
    { int k = n <= 256 ? sig_of((uintptr_t)__builtin_frame_address(0), ret) : 0; g_sidx[i] = k; if (k) { g_sig[k].live++; g_sig[k].bytes += n; } }
''')
rep('''        g_mlive[g_ms[i].mod] -= n; g_mcount[g_ms[i].mod]--;
''','''        g_mlive[g_ms[i].mod] -= n; g_mcount[g_ms[i].mod]--;
        if (g_sidx[i]) { g_sig[g_sidx[i]].live--; g_sig[g_sidx[i]].bytes -= n; }
''')
rep('g_ms[i] = g_ms[j]; g_ms[j].p = 0; i = j;','g_ms[i] = g_ms[j]; g_sidx[i] = g_sidx[j]; g_ms[j].p = 0; i = j;')
rep('        g_ms = calloc(MSLOTS, sizeof *g_ms);\n','        g_sig = calloc(NSIG, sizeof *g_sig); g_sidx = calloc(MSLOTS, 2);\n        g_ms = calloc(MSLOTS, sizeof *g_ms);\n')
rep('            // by block size, per library; the biggest','            sig_report();\n            // by block size, per library; the biggest')
open(p,'w').write(s); print('ok')
