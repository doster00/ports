// Co-simulation: a small reference interpreter for the integer PowerPC instructions, written from the
// instruction definitions (64-bit intermediate arithmetic for carries, explicit masks), independently
// of tools/ppc2c.py. Code translated with PPC2C_ITRACE=lo-hi calls ppc_itrace() before each instruction;
// the hook replays the PREVIOUS instruction on a shadow CPU and compares it with what the translated
// code did: registers, CR, carry, LR, CTR, the value a store left in memory and where control went.
// The first report names the mistranslated instruction. Memory is shared, which is sound because no
// instruction reads memory that it also writes. Floating point is not interpreted: the shadow resyncs.
#ifdef PPC_ITRACE
#include "ppc.h"
#include <stdio.h>
#include <stdlib.h>

static CPU s;                 // shadow
static u32 g_prev; static int g_have, g_reports;
static unsigned long long g_steps, g_resyncs;

static u32 mask32(unsigned mb, unsigned me)
{
    u32 a = 0xFFFFFFFFu >> mb, b = 0xFFFFFFFFu << (31 - me);
    return mb <= me ? (a & b) : (a | b);
}
static u32 rol(u32 v, unsigned n) { n &= 31; return n ? (v << n) | (v >> (32 - n)) : v; }
static void rec(CPU *c, u32 v) { s32 x = (s32)v; c->cr[0] = (u8)((x < 0 ? 8 : x > 0 ? 4 : 2) | c->so); }
static void cmps(CPU *c, int f, s32 a, s32 b) { c->cr[f] = (u8)((a < b ? 8 : a > b ? 4 : 2) | c->so); }
static void cmpu(CPU *c, int f, u32 a, u32 b) { c->cr[f] = (u8)((a < b ? 8 : a > b ? 4 : 2) | c->so); }
static u32 add3(CPU *c, u32 a, u32 b, u32 cin, int setca)
{
    u64 t = (u64)a + (u64)b + (u64)cin;
    if (setca) c->ca = (u8)((t >> 32) & 1);
    return (u32)t;
}
static int crbit(CPU *c, int i) { return (c->cr[i >> 2] >> (3 - (i & 3))) & 1; }
static void setcrbit(CPU *c, int i, int v) { u8 m = (u8)(8 >> (i & 3)); c->cr[i >> 2] = (u8)((c->cr[i >> 2] & ~m) | (v ? m : 0)); }

enum { K_OK, K_CALL, K_RET, K_UNKNOWN };
// executes one instruction on c; *next = address that follows; *st_ea/*st_len/*st_val describe a store
static int step(CPU *c, u32 pc, u32 *next, u32 *st_ea, int *st_len, u32 *st_val)
{
    u32 w = rd32(pc);
    unsigned op = w >> 26, D = (w >> 21) & 31, A = (w >> 16) & 31, B = (w >> 11) & 31;
    s32 simm = (s16)(w & 0xFFFF); u32 uimm = w & 0xFFFF;
    u32 *r = c->r;
    int kind = K_OK;
    *next = pc + 4; *st_len = 0;
#define EA_D ((A ? r[A] : 0) + (u32)simm)
#define EA_X ((A ? r[A] : 0) + r[B])
#define STORE(ea, len, val) do { *st_ea = (ea); *st_len = (len); *st_val = (val); } while (0)
    switch (op) {
    case 7:  r[D] = (u32)((s32)r[A] * simm); break;
    case 8:  r[D] = add3(c, ~r[A], (u32)simm, 1, 1); break;
    case 10: cmpu(c, (w >> 23) & 7, r[A], uimm); break;
    case 11: cmps(c, (w >> 23) & 7, (s32)r[A], simm); break;
    case 12: r[D] = add3(c, r[A], (u32)simm, 0, 1); break;
    case 13: r[D] = add3(c, r[A], (u32)simm, 0, 1); rec(c, r[D]); break;
    case 14: r[D] = (A ? r[A] : 0) + (u32)simm; break;
    case 15: r[D] = (A ? r[A] : 0) + (uimm << 16); break;
    case 16: {
        unsigned bo = D, bi = A; int ok = 1;
        if (!(bo & 4)) { c->ctr--; ok = (bo & 2) ? c->ctr == 0 : c->ctr != 0; }
        if (!(bo & 16)) ok = ok && (crbit(c, (int)bi) == ((bo >> 3) & 1));
        if (w & 1) { c->lr = pc + 4; kind = K_CALL; }
        if (ok) *next = (u32)((s32)(s16)(w & 0xFFFC)) + ((w & 2) ? 0 : pc);
        break;
    }
    case 18: {
        s32 li = (s32)(w & 0x03FFFFFC); if (li & 0x02000000) li -= 0x04000000;
        if (w & 1) { c->lr = pc + 4; kind = K_CALL; }
        *next = (u32)li + ((w & 2) ? 0 : pc);
        break;
    }
    case 19: {
        unsigned xo = (w >> 1) & 0x3FF;
        if (xo == 16 || xo == 528) {
            unsigned bo = D, bi = A; int ok = 1;
            if (!(bo & 4)) { c->ctr--; ok = (bo & 2) ? c->ctr == 0 : c->ctr != 0; }
            if (!(bo & 16)) ok = ok && (crbit(c, (int)bi) == ((bo >> 3) & 1));
            u32 target = (xo == 16 ? c->lr : c->ctr) & ~3u;
            if (w & 1) { c->lr = pc + 4; kind = K_CALL; } else kind = K_RET;
            if (ok) *next = target; else if (kind == K_RET) kind = K_OK;
        } else if (xo == 0) c->cr[(w >> 23) & 7] = c->cr[(w >> 18) & 7];
        else {
            int a = crbit(c, (int)A), b = crbit(c, (int)B), v;
            switch (xo) {
            case 33: v = !(a | b); break;  case 129: v = a & !b; break; case 193: v = a ^ b; break;
            case 225: v = !(a & b); break; case 257: v = a & b; break;  case 289: v = !(a ^ b); break;
            case 417: v = a | !b; break;   case 449: v = a | b; break;
            case 150: return K_OK;         // isync
            default: return K_UNKNOWN;
            }
            setcrbit(c, (int)D, v);
        }
        break;
    }
    case 20: { u32 m = mask32((w >> 6) & 31, (w >> 1) & 31); r[A] = (rol(r[D], B) & m) | (r[A] & ~m); if (w & 1) rec(c, r[A]); break; }
    case 21: r[A] = rol(r[D], B) & mask32((w >> 6) & 31, (w >> 1) & 31); if (w & 1) rec(c, r[A]); break;
    case 23: r[A] = rol(r[D], r[B] & 31) & mask32((w >> 6) & 31, (w >> 1) & 31); if (w & 1) rec(c, r[A]); break;
    case 24: r[A] = r[D] | uimm; break;
    case 25: r[A] = r[D] | (uimm << 16); break;
    case 26: r[A] = r[D] ^ uimm; break;
    case 27: r[A] = r[D] ^ (uimm << 16); break;
    case 28: r[A] = r[D] & uimm; rec(c, r[A]); break;
    case 29: r[A] = r[D] & (uimm << 16); rec(c, r[A]); break;
    case 32: r[D] = rd32(EA_D); break;
    case 33: { u32 ea = r[A] + (u32)simm; r[D] = rd32(ea); r[A] = ea; break; }
    case 34: r[D] = rd8(EA_D); break;
    case 35: { u32 ea = r[A] + (u32)simm; r[D] = rd8(ea); r[A] = ea; break; }
    case 36: STORE(EA_D, 4, r[D]); break;
    case 37: { u32 ea = r[A] + (u32)simm; STORE(ea, 4, r[D]); r[A] = ea; break; }
    case 38: STORE(EA_D, 1, r[D] & 0xFF); break;
    case 39: { u32 ea = r[A] + (u32)simm; STORE(ea, 1, r[D] & 0xFF); r[A] = ea; break; }
    case 40: r[D] = rd16(EA_D); break;
    case 41: { u32 ea = r[A] + (u32)simm; r[D] = rd16(ea); r[A] = ea; break; }
    case 42: r[D] = (u32)(s32)(s16)rd16(EA_D); break;
    case 43: { u32 ea = r[A] + (u32)simm; r[D] = (u32)(s32)(s16)rd16(ea); r[A] = ea; break; }
    case 44: STORE(EA_D, 2, r[D] & 0xFFFF); break;
    case 45: { u32 ea = r[A] + (u32)simm; STORE(ea, 2, r[D] & 0xFFFF); r[A] = ea; break; }
    case 46: { u32 ea = EA_D; for (unsigned i = D; i < 32; i++, ea += 4) r[i] = rd32(ea); break; }
    case 47: break;                      // stmw: registers unchanged, memory not checked
    case 31: {
        unsigned xo = (w >> 1) & 0x3FF, x9 = xo & 0x1FF;
        int rc_reg = -1;
        switch (xo) {
        case 0:   cmps(c, (w >> 23) & 7, (s32)r[A], (s32)r[B]); break;
        case 32:  cmpu(c, (w >> 23) & 7, r[A], r[B]); break;
        case 19:  r[D] = cr_get(c); break;
        case 144: cr_set(c, r[D], (w >> 12) & 0xFF); break;
        case 23:  r[D] = rd32(EA_X); break;
        case 55:  { u32 ea = r[A] + r[B]; r[D] = rd32(ea); r[A] = ea; break; }
        case 87:  r[D] = rd8(EA_X); break;
        case 119: { u32 ea = r[A] + r[B]; r[D] = rd8(ea); r[A] = ea; break; }
        case 279: r[D] = rd16(EA_X); break;
        case 311: { u32 ea = r[A] + r[B]; r[D] = rd16(ea); r[A] = ea; break; }
        case 343: r[D] = (u32)(s32)(s16)rd16(EA_X); break;
        case 375: { u32 ea = r[A] + r[B]; r[D] = (u32)(s32)(s16)rd16(ea); r[A] = ea; break; }
        case 151: STORE(EA_X, 4, r[D]); break;
        case 183: { u32 ea = r[A] + r[B]; STORE(ea, 4, r[D]); r[A] = ea; break; }
        case 215: STORE(EA_X, 1, r[D] & 0xFF); break;
        case 247: { u32 ea = r[A] + r[B]; STORE(ea, 1, r[D] & 0xFF); r[A] = ea; break; }
        case 407: STORE(EA_X, 2, r[D] & 0xFFFF); break;
        case 439: { u32 ea = r[A] + r[B]; STORE(ea, 2, r[D] & 0xFFFF); r[A] = ea; break; }
        case 28:  r[A] = r[D] & r[B]; rc_reg = (int)A; break;
        case 60:  r[A] = r[D] & ~r[B]; rc_reg = (int)A; break;
        case 124: r[A] = ~(r[D] | r[B]); rc_reg = (int)A; break;
        case 284: r[A] = ~(r[D] ^ r[B]); rc_reg = (int)A; break;
        case 316: r[A] = r[D] ^ r[B]; rc_reg = (int)A; break;
        case 412: r[A] = r[D] | ~r[B]; rc_reg = (int)A; break;
        case 444: r[A] = r[D] | r[B]; rc_reg = (int)A; break;
        case 476: r[A] = ~(r[D] & r[B]); rc_reg = (int)A; break;
        case 24:  { u32 n = r[B] & 63; r[A] = n > 31 ? 0 : r[D] << n; rc_reg = (int)A; break; }
        case 536: { u32 n = r[B] & 63; r[A] = n > 31 ? 0 : r[D] >> n; rc_reg = (int)A; break; }
        case 792: {
            u32 n = r[B] & 63; s64 v = (s64)(s32)r[D];
            if (n > 31) { r[A] = v < 0 ? 0xFFFFFFFFu : 0; c->ca = v < 0; }
            else { r[A] = (u32)(v >> n); c->ca = v < 0 && ((u64)v & ((1ull << n) - 1)) != 0; }
            rc_reg = (int)A; break;
        }
        case 824: {
            unsigned n = B; s64 v = (s64)(s32)r[D];
            r[A] = (u32)(v >> n); c->ca = v < 0 && ((u64)v & ((1ull << n) - 1)) != 0;
            rc_reg = (int)A; break;
        }
        case 26:  { u32 v = r[D]; unsigned n = 0; while (n < 32 && !(v & 0x80000000u)) { v <<= 1; n++; } r[A] = n; rc_reg = (int)A; break; }
        case 922: r[A] = (u32)(s32)(s16)r[D]; rc_reg = (int)A; break;
        case 954: r[A] = (u32)(s32)(s8)r[D]; rc_reg = (int)A; break;
        case 11:  r[D] = (u32)(((u64)r[A] * (u64)r[B]) >> 32); rc_reg = (int)D; break;
        case 75:  r[D] = (u32)((u64)((s64)(s32)r[A] * (s64)(s32)r[B]) >> 32); rc_reg = (int)D; break;
        case 339: { unsigned spr = ((w >> 16) & 31) | ((w >> 6) & 0x3E0);
                    if (spr == 8) r[D] = c->lr; else if (spr == 9) r[D] = c->ctr; else if (spr == 1) r[D] = xer_get(c); else return K_UNKNOWN; break; }
        case 467: { unsigned spr = ((w >> 16) & 31) | ((w >> 6) & 0x3E0);
                    if (spr == 8) c->lr = r[D]; else if (spr == 9) c->ctr = r[D]; else if (spr == 1) xer_set(c, r[D]); else return K_UNKNOWN; break; }
        default:
            switch (x9) {                // arithmetic: bit 9 of xo is OE (overflow not modelled)
            case 8:   r[D] = add3(c, ~r[A], r[B], 1, 1); break;
            case 10:  r[D] = add3(c, r[A], r[B], 0, 1); break;
            case 40:  r[D] = add3(c, ~r[A], r[B], 1, 0); break;
            case 104: r[D] = add3(c, ~r[A], 0, 1, 0); break;
            case 136: r[D] = add3(c, ~r[A], r[B], c->ca, 1); break;
            case 138: r[D] = add3(c, r[A], r[B], c->ca, 1); break;
            case 200: r[D] = add3(c, ~r[A], 0, c->ca, 1); break;
            case 202: r[D] = add3(c, r[A], 0, c->ca, 1); break;
            case 232: r[D] = add3(c, ~r[A], 0xFFFFFFFFu, c->ca, 1); break;
            case 234: r[D] = add3(c, r[A], 0xFFFFFFFFu, c->ca, 1); break;
            case 235: r[D] = (u32)((s64)(s32)r[A] * (s64)(s32)r[B]); break;
            case 266: r[D] = add3(c, r[A], r[B], 0, 0); break;
            case 459: r[D] = r[B] ? r[A] / r[B] : 0; break;
            case 491: { s32 a = (s32)r[A], b = (s32)r[B]; r[D] = (b == 0 || (a == INT32_MIN && b == -1)) ? (a < 0 ? 0xFFFFFFFFu : 0) : (u32)(a / b); break; }
            default: return K_UNKNOWN;
            }
            rc_reg = (int)D;
        }
        if ((w & 1) && rc_reg >= 0) rec(c, r[rc_reg]);
        break;
    }
    default: return K_UNKNOWN;
    }
    return kind;
}

static void resync(const CPU *c) { s = *c; g_resyncs++; }

void ppc_itrace(CPU *c, u32 pc)
{
    static int last_kind;
    if (g_have) {
        u32 next, ea = 0, val = 0; int len = 0;
        u32 w = rd32(g_prev);
        int kind = step(&s, g_prev, &next, &ea, &len, &val);
        g_steps++;
        if (kind == K_UNKNOWN || kind == K_RET) resync(c);   // a return leaves the function: start afresh
        else if (next != pc) {
            // a call into untraced code comes back at the instruction after it; a return leaves the range
            if (kind == K_CALL || kind == K_RET || last_kind == K_CALL) resync(c);
            else {
                if (g_reports++ < 12)
                    fprintf(stderr, "[cosim] CONTROL: after 0x%08x (%08x) the interpreter goes to 0x%08x, the translated code is at 0x%08x\n", g_prev, w, next, pc);
                resync(c);
            }
        } else {
            const char *what = NULL; u32 got = 0, want = 0; int idx = -1;
            for (int i = 0; i < 32 && !what; i++) if (s.r[i] != c->r[i]) { what = "r"; idx = i; want = s.r[i]; got = c->r[i]; }
            for (int i = 0; i < 8 && !what; i++) if (s.cr[i] != c->cr[i]) { what = "cr"; idx = i; want = s.cr[i]; got = c->cr[i]; }
            if (!what && s.ca != c->ca) { what = "carry"; want = s.ca; got = c->ca; }
            if (!what && s.lr != c->lr) { what = "lr"; want = s.lr; got = c->lr; }
            if (!what && s.ctr != c->ctr) { what = "ctr"; want = s.ctr; got = c->ctr; }
            if (!what && len) {
                u32 mem = len == 4 ? rd32(ea) : len == 2 ? rd16(ea) : rd8(ea);
                if (mem != val) { what = "store"; idx = len; want = val; got = mem; }
            }
            if (what) {
                if (g_reports++ < 12)
                    fprintf(stderr, "[cosim] MISMATCH at 0x%08x (%08x): %s%s%d expected 0x%08x, translated code has 0x%08x  (step %llu)\n",
                            g_prev, w, what, idx >= 0 ? " " : "", idx, want, got, g_steps);
                resync(c);
            }
        }
        last_kind = kind;
    } else { s = *c; g_have = 1; }
    g_prev = pc;
}

__attribute__((destructor)) static void cosim_summary(void)
{
    if (g_steps) fprintf(stderr, "[cosim] %llu instructions checked, %d reports, %llu resyncs\n", g_steps, g_reports, g_resyncs);
}
#else
typedef int ppc_interp_unused;
#endif
