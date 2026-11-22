// Runtime interface of the recompiled code: guest CPU state, big-endian guest memory, helpers.
// Every guest function is `void fn_XXXXXXXX(CPU *c)`. The CPU is a parameter (not a global) so that
// each guest thread can later run on its own host stack with its own register set.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

typedef union { double d; u64 u; } fpr_t;

typedef struct CPU {
    u32 r[32];
    fpr_t f[32];        // FPR / paired-single slot 0
    double ps1[32];     // paired-single slot 1
    u8 cr[8];           // per field: 8 = LT, 4 = GT, 2 = EQ, 1 = SO
    u32 lr, ctr;
    u8 ca, so, ov, xer_count;
    u32 gqr[8];
    u32 fpscr, msr;
    u32 spr[1024];      // the rest (BATs, HID, SRR...): kept as plain values
    void *host;         // per-thread data of the Wii layer
} CPU;

typedef void (*ppc_fn)(CPU *);

// Guest memory: MEM1 at 0x80000000 (and its 0xC0000000 mirror), MEM2 at 0x90000000 (0xD0000000),
// reached by dropping the two top address bits. ppc_mem points at a reservation that covers both.
extern u8 *ppc_mem;
#define MA(a) (ppc_mem + ((u32)(a) & 0x3FFFFFFFu))

static inline u8  rd8 (u32 a) { return *MA(a); }
static inline u16 rd16(u32 a) { u16 v; memcpy(&v, MA(a), 2); return __builtin_bswap16(v); }
static inline u32 rd32(u32 a) { u32 v; memcpy(&v, MA(a), 4); return __builtin_bswap32(v); }
static inline u64 rd64(u32 a) { u64 v; memcpy(&v, MA(a), 8); return __builtin_bswap64(v); }
static inline void wr8 (u32 a, u8 v)  { *MA(a) = v; }
static inline void wr16(u32 a, u16 v) { v = __builtin_bswap16(v); memcpy(MA(a), &v, 2); }
static inline void wr32(u32 a, u32 v) { v = __builtin_bswap32(v); memcpy(MA(a), &v, 4); }
static inline void wr64(u32 a, u64 v) { v = __builtin_bswap64(v); memcpy(MA(a), &v, 8); }
static inline float rdf32(u32 a) { u32 v = rd32(a); float f; memcpy(&f, &v, 4); return f; }
static inline void wrf32(u32 a, float f) { u32 v; memcpy(&v, &f, 4); wr32(a, v); }

static inline u32 rotl32(u32 v, unsigned n) { n &= 31; return n ? (v << n) | (v >> (32 - n)) : v; }
static inline void cr_s(CPU *c, int f, s32 a, s32 b) { c->cr[f] = (u8)((a < b ? 8 : a > b ? 4 : 2) | c->so); }
static inline void cr_u(CPU *c, int f, u32 a, u32 b) { c->cr[f] = (u8)((a < b ? 8 : a > b ? 4 : 2) | c->so); }
static inline void cr_f(CPU *c, int f, double a, double b) { c->cr[f] = (u8)(a < b ? 8 : a > b ? 4 : a == b ? 2 : 1); }
static inline u32 cr_get(const CPU *c)
{
    u32 v = 0;
    for (int i = 0; i < 8; i++) v = (v << 4) | (c->cr[i] & 15);
    return v;
}
static inline void cr_set(CPU *c, u32 v, u32 mask8)
{
    for (int i = 0; i < 8; i++)
        if (mask8 & (0x80u >> i)) c->cr[i] = (u8)((v >> (28 - 4 * i)) & 15);
}
static inline u32 crb(const CPU *c, int bit) { return (c->cr[bit >> 2] >> (3 - (bit & 3))) & 1; }
static inline void crb_set(CPU *c, int bit, u32 v)
{
    u8 m = (u8)(8 >> (bit & 3));
    c->cr[bit >> 2] = (u8)((c->cr[bit >> 2] & ~m) | (v ? m : 0));
}
static inline u32 xer_get(const CPU *c) { return ((u32)c->so << 31) | ((u32)c->ov << 30) | ((u32)c->ca << 29) | c->xer_count; }
static inline void xer_set(CPU *c, u32 v) { c->so = (v >> 31) & 1; c->ov = (v >> 30) & 1; c->ca = (v >> 29) & 1; c->xer_count = v & 0x7F; }

// float -> int32 the PowerPC way (saturating, NaN -> minimum); the FPR gets the integer in its low word
static inline u64 fp_to_s32_bits(double v, int truncate)
{
    s32 i;
    if (v != v) i = INT32_MIN;
    else {
        if (!truncate) v = nearbyint(v);
        i = v >= 2147483647.0 ? INT32_MAX : v <= -2147483648.0 ? INT32_MIN : (s32)v;
    }
    return 0xFFF8000000000000ull | (u32)i;
}
// a single-precision result fills both paired-single slots (HID2.PSE is on for every Wii game)
#define FS(n, expr) do { double v_ = (double)(float)(expr); c->f[n].d = v_; c->ps1[n] = v_; } while (0)

// Built with -DPPC_TRACE every function notes its address in a ring on entry (debug builds only:
// it costs a store per call). ppc_trace_dump() prints the most recent ones.
#ifdef PPC_TRACE
extern u32 ppc_trace_ring[4096];
extern unsigned ppc_trace_pos;
extern u64 ppc_trace_calls;
extern u8 ppc_first_seen[];
extern int ppc_first_on;
void ppc_first_log(u32 a);
#define PPC_ENTER(a) do { ppc_trace_ring[ppc_trace_pos++ & 4095] = (a); ppc_trace_calls++; \
    if (__builtin_expect(ppc_first_on, 0) && !ppc_first_seen[((a) - 0x80004000u) >> 2]) ppc_first_log(a); } while (0)
#else
#define PPC_ENTER(a) ((void)0)
#endif
void ppc_trace_dump(int last);

// Loop back-edges: every iteration spends one unit of a shared budget; when it runs out the runtime
// gets a chance to deliver due interrupts and switch threads (rt/threads.c).
extern int ppc_loop_budget;
void ppc_backedge(CPU *c);
#define PPC_LOOP(c) do { if (__builtin_expect(--ppc_loop_budget <= 0, 0)) ppc_backedge(c); } while (0)

// Co-simulation (debug): with -DPPC_ITRACE, code translated with PPC2C_ITRACE=lo-hi calls this before
// every instruction; rt/ppc_interp.c replays the previous one in a reference interpreter and compares.
#ifdef PPC_ITRACE
void ppc_itrace(CPU *c, u32 pc);
#define PPC_I(pc) ppc_itrace(c, pc)
#else
#define PPC_I(pc) ((void)0)
#endif

// ---- provided by the runtime (rt/ppc_rt.c) ----
void ppc_call_indirect(CPU *c, u32 addr);                    // bctrl / blrl / tail jump through CTR
void ppc_unimpl(CPU *c, u32 pc, const char *what);           // instruction outside the translated set
void ppc_psq_l(CPU *c, u32 ea, int fd, int w, int i);        // quantized load / store through GQR[i]
void ppc_psq_st(CPU *c, u32 ea, int fs, int w, int i);
u32 ppc_mfspr(CPU *c, int spr);
void ppc_mtspr(CPU *c, int spr, u32 v);
u32 ppc_mftb(CPU *c, int upper);
