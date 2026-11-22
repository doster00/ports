// Minimal runtime of the recompiled code: guest memory, the address -> function table, the helpers
// declared in ppc.h. The Wii layer (OS, DVD, GX...) is not here yet.
#include "ppc.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

typedef struct { u32 addr; ppc_fn fn; } ppc_func_entry;
extern const unsigned ppc_func_count;
extern const ppc_func_entry ppc_funcs[];

u8 *ppc_mem;
#define TEXT_BASE 0x80004000u
static ppc_fn *g_direct;          // one slot per 4 bytes of the main executable's text
static u32 g_direct_slots;
int ppc_unimpl_fatal = 1;

int ppc_init(void)
{
#ifdef PPC_TRACE
    ppc_first_on = getenv("PPC_FIRSTCALLS") != NULL;
#endif
    // 512 MB of address space covers MEM1 (0x80000000 -> offset 0) and MEM2 (0x90000000 -> 0x10000000);
    // 64 KB more hold the locked cache (0xE0000000 -> 0x20000000, 16 KB used as plain memory: the DMA
    // that would move it to and from RAM is a memcpy in the Wii layer). Only the pages the game
    // touches are ever backed by real memory.
    ppc_mem = mmap(NULL, 0x20010000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (ppc_mem == MAP_FAILED) { perror("mmap guest memory"); return -1; }
    u32 last = ppc_funcs[ppc_func_count - 1].addr;
    g_direct_slots = (last - TEXT_BASE) / 4 + 1;
    g_direct = calloc(g_direct_slots, sizeof *g_direct);
    if (!g_direct) return -1;
    for (unsigned i = 0; i < ppc_func_count; i++) g_direct[(ppc_funcs[i].addr - TEXT_BASE) / 4] = ppc_funcs[i].fn;
    return 0;
}

ppc_fn ppc_lookup(u32 addr)
{
    u32 slot = (addr - TEXT_BASE) / 4;
    if ((addr & 3) || addr < TEXT_BASE || slot >= g_direct_slots) return NULL;
    return g_direct[slot];
}

void ppc_call_indirect(CPU *c, u32 addr)
{
    ppc_fn fn = ppc_lookup(addr);
    if (fn) { fn(c); return; }
    fprintf(stderr, "[ppc] indirect call to 0x%08x, which is not a translated function (lr 0x%08x)\n", addr, c->lr);
    abort();
}

void ppc_unimpl(CPU *c, u32 pc, const char *what)
{
    fprintf(stderr, "[ppc] untranslated instruction at 0x%08x: %s (lr 0x%08x)\n", pc, what, c->lr);
    if (ppc_unimpl_fatal) abort();
}

// Quantized loads/stores (psq_l, psq_st): GQR[i] holds the element type and a power-of-two scale.
static inline double dequant(u32 s) { return s < 32 ? 1.0 / (double)(1u << s) : (double)(1ull << (64 - s)); }
static inline double quant(u32 s) { return s < 32 ? (double)(1u << s) : 1.0 / (double)(1ull << (64 - s)); }
static double q_load(u32 ea, int type, u32 scale, u32 *size)
{
    switch (type) {
    case 4: *size = 1; return (double)rd8(ea) * dequant(scale);
    case 5: *size = 2; return (double)rd16(ea) * dequant(scale);
    case 6: *size = 1; return (double)(s8)rd8(ea) * dequant(scale);
    case 7: *size = 2; return (double)(s16)rd16(ea) * dequant(scale);
    default: *size = 4; return (double)rdf32(ea);
    }
}
static u32 q_store(u32 ea, int type, u32 scale, double v)
{
    double x = v * quant(scale);
    switch (type) {
    case 4: wr8(ea, (u8)(x != x ? 0 : x < 0 ? 0 : x > 255 ? 255 : (s32)x)); return 1;
    case 5: wr16(ea, (u16)(x != x ? 0 : x < 0 ? 0 : x > 65535 ? 65535 : (s32)x)); return 2;
    case 6: wr8(ea, (u8)(s8)(x != x ? 0 : x < -128 ? -128 : x > 127 ? 127 : (s32)x)); return 1;
    case 7: wr16(ea, (u16)(s16)(x != x ? 0 : x < -32768 ? -32768 : x > 32767 ? 32767 : (s32)x)); return 2;
    default: wrf32(ea, (float)v); return 4;
    }
}
void ppc_psq_l(CPU *c, u32 ea, int fd, int w, int i)
{
    u32 g = c->gqr[i], size;
    int type = (g >> 16) & 7; u32 scale = (g >> 24) & 63;
    double a = q_load(ea, type, scale, &size);
    c->f[fd].d = a;
    c->ps1[fd] = w ? 1.0 : q_load(ea + size, type, scale, &size);
}
void ppc_psq_st(CPU *c, u32 ea, int fs, int w, int i)
{
    u32 g = c->gqr[i];
    int type = g & 7; u32 scale = (g >> 8) & 63;
    u32 size = q_store(ea, type, scale, c->f[fs].d);
    if (!w) q_store(ea + size, type, scale, c->ps1[fs]);
}

#ifdef PPC_TRACE
// PPC_FIRSTCALLS=1: every function is logged the first time it is entered, in order - the boot sequence
u8 ppc_first_seen[(0x80623000u - 0x80004000u) / 4 + 1];
int ppc_first_on;
void ppc_first_log(u32 a)
{
    ppc_first_seen[(a - 0x80004000u) >> 2] = 1;
    fprintf(stderr, "[first] %08x\n", a);
}
u32 ppc_trace_ring[4096];
unsigned ppc_trace_pos;
u64 ppc_trace_calls;
// the last `last` function entries, with runs of the same short cycle folded ("x N")
void ppc_trace_dump(int last)
{
    unsigned end = ppc_trace_pos, n = end < 4096 ? end : 4096;
    if ((unsigned)last > n) last = (int)n;
    fprintf(stderr, "[ppc] %llu calls so far; last %d function entries (oldest first):\n", (unsigned long long)ppc_trace_calls, last);
    u32 prev = 0; int rep = 0;
    for (unsigned i = end - (unsigned)last; i != end; i++) {
        u32 a = ppc_trace_ring[i & 4095];
        if (a == prev) { rep++; continue; }
        if (rep) fprintf(stderr, " x%d", rep + 1);
        fprintf(stderr, "%s fn_%08x", prev ? "\n" : "", a);
        prev = a; rep = 0;
    }
    if (rep) fprintf(stderr, " x%d", rep + 1);
    fprintf(stderr, "\n");
    // which functions make up the recent activity
    u32 seen[64]; unsigned cnt[64]; int k = 0;
    for (unsigned i = end - n; i != end; i++) {
        u32 a = ppc_trace_ring[i & 4095]; int j;
        for (j = 0; j < k; j++) if (seen[j] == a) { cnt[j]++; break; }
        if (j == k && k < 64) { seen[k] = a; cnt[k++] = 1; }
    }
    fprintf(stderr, "[ppc] distinct functions in the last %u entries: %d%s\n", n, k, k == 64 ? "+" : "");
    for (int j = 0; j < k && j < 24; j++) fprintf(stderr, "   fn_%08x %u\n", seen[j], cnt[j]);
}
#else
void ppc_trace_dump(int last) { (void)last; }
#endif

#include <stdarg.h>
void hle_log(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fputs("[hle] ", stderr); vfprintf(stderr, fmt, ap); fputc('\n', stderr);
    va_end(ap);
}
void hle_note_once(const char *fmt, ...)
{
    static const char *seen[256]; static int n;
    for (int i = 0; i < n; i++) if (seen[i] == fmt) return;
    if (n < 256) seen[n++] = fmt;
    va_list ap; va_start(ap, fmt);
    fputs("[hle] ", stderr); vfprintf(stderr, fmt, ap); fputc('\n', stderr);
    va_end(ap);
}

u32 ppc_mfspr(CPU *c, int spr) { return c->spr[spr & 1023]; }
void ppc_mtspr(CPU *c, int spr, u32 v) { c->spr[spr & 1023] = v; }

// Time base: the Wii's bus clock is 243 MHz and the time base ticks at a quarter of it.
#include <time.h>
u32 ppc_mftb(CPU *c, int upper)
{
    (void)c;
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    u64 ticks = (u64)ts.tv_sec * 60750000ull + (u64)ts.tv_nsec * 243ull / 4000ull;
    return upper ? (u32)(ticks >> 32) : (u32)ticks;
}
