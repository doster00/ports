#!/usr/bin/env python3
"""PowerPC (Gekko/Broadway) -> C translator for the static recompilation.

Input: the DOL, analysis/functions.csv and analysis/labels.csv (tools/ppcmap.py).
Output (in <outdir>): funcs.h (prototypes), recomp_NN.c (the functions), table.c (address -> function).

One guest function = one C function `void fn_ADDR(CPU *c)`. Branches inside it are gotos, `bl` is a C
call, `blr` a return, `bctr` a switch over the function's jump-table labels (else a tail call through
the table). Instructions that only make sense on the real hardware call ppc_unimpl(): the functions
that hold them belong to the SDK's low level and are replaced by the native layer, not translated.
"""
import collections, csv, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppcmap import Dol, sx

FUNCS_PER_FILE = 1200

def R(n): return f"c->r[{n}]"
def F(n): return f"c->f[{n}].d"
def FU(n): return f"c->f[{n}].u"
def P1(n): return f"c->ps1[{n}]"

def mask(mb, me):
    m = 0
    i = mb
    while True:
        m |= 1 << (31 - i)
        if i == me: break
        i = (i + 1) & 31
    return m

class Unimpl(Exception):
    pass

class Translator:
    def __init__(self, dol, funcs, labels):
        self.dol, self.funcs, self.labels = dol, funcs, labels
        self.stats = collections.Counter()

    # ---- effective addresses ----
    def ea_d(self, w):
        ra, d = (w >> 16) & 31, sx(w & 0xFFFF, 16)
        if ra == 0: return f"0x{d & 0xFFFFFFFF:08x}u"
        return f"({R(ra)} + {d})" if d else R(ra)
    def ea_x(self, w):
        ra, rb = (w >> 16) & 31, (w >> 11) & 31
        return R(rb) if ra == 0 else f"({R(ra)} + {R(rb)})"

    def load(self, w, expr, update, indexed):
        rd, ra = (w >> 21) & 31, (w >> 16) & 31
        ea = self.ea_x(w) if indexed else self.ea_d(w)
        if update: return f"{{ u32 ea = {ea}; {R(rd)} = {expr.format(ea='ea')}; {R(ra)} = ea; }}"
        return f"{R(rd)} = {expr.format(ea=ea)};"
    def store(self, w, fn, val, update, indexed):
        ra = (w >> 16) & 31
        ea = self.ea_x(w) if indexed else self.ea_d(w)
        if update: return f"{{ u32 ea = {ea}; {fn}(ea, {val}); {R(ra)} = ea; }}"
        return f"{fn}({ea}, {val});"
    def fload(self, w, single, update, indexed):
        fd, ra = (w >> 21) & 31, (w >> 16) & 31
        ea = self.ea_x(w) if indexed else self.ea_d(w)
        body = (f"{{ double v = rdf32(ea); {F(fd)} = v; {P1(fd)} = v; }}" if single else f"{FU(fd)} = rd64(ea);")
        return f"{{ u32 ea = {ea}; {body}" + (f" {R(ra)} = ea;" if update else "") + " }"
    def fstore(self, w, single, update, indexed):
        fs, ra = (w >> 21) & 31, (w >> 16) & 31
        ea = self.ea_x(w) if indexed else self.ea_d(w)
        body = f"wrf32(ea, (float){F(fs)});" if single else f"wr64(ea, {FU(fs)});"
        return f"{{ u32 ea = {ea}; {body}" + (f" {R(ra)} = ea;" if update else "") + " }"

    def rc(self, w, reg):
        return f" cr_s(c, 0, (s32){R(reg)}, 0);" if w & 1 else ""

    # ---- one non-branch instruction ----
    def insn(self, pc, w):
        op = w >> 26
        rd = rs = (w >> 21) & 31
        ra, rb = (w >> 16) & 31, (w >> 11) & 31
        simm, uimm = sx(w & 0xFFFF, 16), w & 0xFFFF
        if op == 7: return f"{R(rd)} = (u32)((s32){R(ra)} * {simm});"
        if op == 8: return f"{{ u32 a = {R(ra)}; {R(rd)} = (u32){simm} - a; c->ca = (u32){simm} >= a; }}"
        if op == 10: return f"cr_u(c, {(w >> 23) & 7}, {R(ra)}, {uimm}u);"
        if op == 11: return f"cr_s(c, {(w >> 23) & 7}, (s32){R(ra)}, {simm});"
        if op in (12, 13):
            s = f"{{ u32 a = {R(ra)}; {R(rd)} = a + (u32){simm}; c->ca = {R(rd)} < a; }}"
            return s + (f" cr_s(c, 0, (s32){R(rd)}, 0);" if op == 13 else "")
        if op == 14: return f"{R(rd)} = " + (f"0x{simm & 0xFFFFFFFF:08x}u;" if ra == 0 else f"{R(ra)} + {simm};")
        if op == 15:
            v = (simm << 16) & 0xFFFFFFFF
            return f"{R(rd)} = " + (f"0x{v:08x}u;" if ra == 0 else f"{R(ra)} + 0x{v:08x}u;")
        if op in (20, 21, 23):
            sh, mb, me = (w >> 11) & 31, (w >> 6) & 31, (w >> 1) & 31
            m = mask(mb, me)
            rot = f"rotl32({R(rs)}, {R(rb)})" if op == 23 else (f"rotl32({R(rs)}, {sh})" if sh else R(rs))
            if op == 20: s = f"{R(ra)} = ({rot} & 0x{m:08x}u) | ({R(ra)} & 0x{~m & 0xFFFFFFFF:08x}u);"
            else: s = f"{R(ra)} = {rot} & 0x{m:08x}u;" if m != 0xFFFFFFFF else f"{R(ra)} = {rot};"
            return s + self.rc(w, ra)
        if op == 24: return "/* nop */;" if w == 0x60000000 else f"{R(ra)} = {R(rs)} | 0x{uimm:x}u;"
        if op == 25: return f"{R(ra)} = {R(rs)} | 0x{uimm << 16:08x}u;"
        if op == 26: return f"{R(ra)} = {R(rs)} ^ 0x{uimm:x}u;"
        if op == 27: return f"{R(ra)} = {R(rs)} ^ 0x{uimm << 16:08x}u;"
        if op == 28: return f"{R(ra)} = {R(rs)} & 0x{uimm:x}u; cr_s(c, 0, (s32){R(ra)}, 0);"
        if op == 29: return f"{R(ra)} = {R(rs)} & 0x{uimm << 16:08x}u; cr_s(c, 0, (s32){R(ra)}, 0);"
        if op in (32, 33): return self.load(w, "rd32({ea})", op & 1, False)
        if op in (34, 35): return self.load(w, "rd8({ea})", op & 1, False)
        if op in (36, 37): return self.store(w, "wr32", R(rs), op & 1, False)
        if op in (38, 39): return self.store(w, "wr8", f"(u8){R(rs)}", op & 1, False)
        if op in (40, 41): return self.load(w, "rd16({ea})", op & 1, False)
        if op in (42, 43): return self.load(w, "(u32)(s32)(s16)rd16({ea})", op & 1, False)
        if op in (44, 45): return self.store(w, "wr16", f"(u16){R(rs)}", op & 1, False)
        if op == 46: return f"{{ u32 ea = {self.ea_d(w)}; for (int i = {rd}; i < 32; i++, ea += 4) c->r[i] = rd32(ea); }}"
        if op == 47: return f"{{ u32 ea = {self.ea_d(w)}; for (int i = {rs}; i < 32; i++, ea += 4) wr32(ea, c->r[i]); }}"
        if op in (48, 49): return self.fload(w, True, op & 1, False)
        if op in (50, 51): return self.fload(w, False, op & 1, False)
        if op in (52, 53): return self.fstore(w, True, op & 1, False)
        if op in (54, 55): return self.fstore(w, False, op & 1, False)
        if op in (56, 57, 60, 61):
            d12 = sx(w & 0xFFF, 12); wbit, gi = (w >> 15) & 1, (w >> 12) & 7
            ea = (f"({R(ra)} + {d12})" if d12 else R(ra)) if ra else f"0x{d12 & 0xFFFFFFFF:08x}u"
            fn = "ppc_psq_l" if op < 60 else "ppc_psq_st"
            return f"{{ u32 ea = {ea}; {fn}(c, ea, {rd}, {wbit}, {gi});" + (f" {R(ra)} = ea;" if op & 1 else "") + " }"
        if op == 17:
            # sc: the Wii SDK's only system call is the cache/sync one (HID0 toggle + sync in the vector);
            # translated code has no caches, so it does nothing
            return "/* sc (SDK sync system call): nothing to do */;"
        if op == 31: return self.op31(pc, w)
        if op == 19: return self.op19(pc, w)
        if op == 59: return self.op59(w)
        if op == 63: return self.op63(w)
        if op == 4: return self.op4(w)
        raise Unimpl(f"op{op}")

    def op31(self, pc, w):
        rd = rs = (w >> 21) & 31
        ra, rb = (w >> 16) & 31, (w >> 11) & 31
        xo = (w >> 1) & 0x3FF
        A, B, S, D = R(ra), R(rb), R(rs), R(rd)
        crf = (w >> 23) & 7
        arith = {8: f"{{ u32 a = {A}, b = {B}; {D} = b - a; c->ca = b >= a; }}",
                 10: f"{{ u32 a = {A}; {D} = a + {B}; c->ca = {D} < a; }}",
                 40: f"{D} = {B} - {A};",
                 104: f"{D} = 0u - {A};",
                 136: f"{{ u64 t = (u64)(u32)~{A} + {B} + c->ca; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 138: f"{{ u64 t = (u64){A} + {B} + c->ca; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 200: f"{{ u64 t = (u64)(u32)~{A} + c->ca; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 202: f"{{ u64 t = (u64){A} + c->ca; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 232: f"{{ u64 t = (u64)(u32)~{A} + c->ca + 0xFFFFFFFFull; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 234: f"{{ u64 t = (u64){A} + c->ca + 0xFFFFFFFFull; {D} = (u32)t; c->ca = (u8)(t >> 32); }}",
                 235: f"{D} = (u32)((s32){A} * (s32){B});",
                 266: f"{D} = {A} + {B};",
                 459: f"{{ u32 b = {B}; {D} = b ? {A} / b : 0; }}",
                 491: f"{{ s32 a = (s32){A}, b = (s32){B}; {D} = (b == 0 || (a == INT32_MIN && b == -1)) ? (a < 0 ? 0xFFFFFFFFu : 0) : (u32)(a / b); }}"}
        if (xo & 0x1FF) in arith and xo not in (136 + 512,) and (xo in arith or (xo & 0x200)):
            return arith[xo & 0x1FF] + self.rc(w, rd)          # OE forms: overflow flag not tracked
        if xo == 11: return f"{D} = (u32)(((u64){A} * (u64){B}) >> 32);" + self.rc(w, rd)
        if xo == 75: return f"{D} = (u32)(((s64)(s32){A} * (s64)(s32){B}) >> 32);" + self.rc(w, rd)
        logic = {28: f"{S} & {B}", 60: f"{S} & ~{B}", 124: f"~({S} | {B})", 284: f"~({S} ^ {B})", 316: f"{S} ^ {B}",
                 412: f"{S} | ~{B}", 444: f"{S} | {B}", 476: f"~({S} & {B})"}
        if xo in logic:
            if xo == 444 and rs == rb: return f"{A} = {S};" + self.rc(w, ra)
            return f"{A} = {logic[xo]};" + self.rc(w, ra)
        if xo == 0: return f"cr_s(c, {crf}, (s32){A}, (s32){B});"
        if xo == 32: return f"cr_u(c, {crf}, {A}, {B});"
        if xo == 19: return f"{D} = cr_get(c);"
        if xo == 144: return f"cr_set(c, {S}, 0x{(w >> 12) & 0xFF:02x});"
        if xo == 24: return f"{{ u32 n = {B} & 63; {A} = n > 31 ? 0 : {S} << n; }}" + self.rc(w, ra)
        if xo == 536: return f"{{ u32 n = {B} & 63; {A} = n > 31 ? 0 : {S} >> n; }}" + self.rc(w, ra)
        if xo == 792:
            return (f"{{ u32 n = {B} & 63; s32 s = (s32){S}; if (n > 31) {{ {A} = s < 0 ? 0xFFFFFFFFu : 0; c->ca = s < 0; }} "
                    f"else {{ {A} = (u32)(s >> n); c->ca = s < 0 && ((u32)s & ((1u << n) - 1)) != 0; }} }}") + self.rc(w, ra)
        if xo == 824:
            sh = rb
            if sh == 0: return f"{A} = {S}; c->ca = 0;" + self.rc(w, ra)
            return f"{{ s32 s = (s32){S}; {A} = (u32)(s >> {sh}); c->ca = s < 0 && ((u32)s & 0x{(1 << sh) - 1:x}u) != 0; }}" + self.rc(w, ra)
        if xo == 26: return f"{{ u32 s = {S}; {A} = s ? (u32)__builtin_clz(s) : 32; }}" + self.rc(w, ra)
        if xo == 922: return f"{A} = (u32)(s32)(s16){S};" + self.rc(w, ra)
        if xo == 954: return f"{A} = (u32)(s32)(s8){S};" + self.rc(w, ra)
        lx = {23: ("rd32({ea})", 0), 55: ("rd32({ea})", 1), 87: ("rd8({ea})", 0), 119: ("rd8({ea})", 1), 279: ("rd16({ea})", 0),
              311: ("rd16({ea})", 1), 343: ("(u32)(s32)(s16)rd16({ea})", 0), 375: ("(u32)(s32)(s16)rd16({ea})", 1),
              534: ("__builtin_bswap32(rd32({ea}))", 0), 790: ("(u32)__builtin_bswap16(rd16({ea}))", 0), 20: ("rd32({ea})", 0)}
        if xo in lx: return self.load(w, lx[xo][0], lx[xo][1], True)
        sxm = {151: ("wr32", S, 0), 183: ("wr32", S, 1), 215: ("wr8", f"(u8){S}", 0), 247: ("wr8", f"(u8){S}", 1),
               407: ("wr16", f"(u16){S}", 0), 439: ("wr16", f"(u16){S}", 1), 662: ("wr32", f"__builtin_bswap32({S})", 0),
               918: ("wr16", f"__builtin_bswap16((u16){S})", 0)}
        if xo in sxm: return self.store(w, sxm[xo][0], sxm[xo][1], sxm[xo][2], True)
        if xo == 150: return self.store(w, "wr32", S, 0, True) + " c->cr[0] = (u8)(2 | c->so);"   # stwcx.: no reservation, always succeeds
        if xo in (535, 567): return self.fload(w, True, xo == 567, True)
        if xo in (599, 631): return self.fload(w, False, xo == 631, True)
        if xo in (663, 695): return self.fstore(w, True, xo == 695, True)
        if xo in (727, 759): return self.fstore(w, False, xo == 759, True)
        if xo == 983: return f"wr32({self.ea_x(w)}, (u32){FU(rs)});"
        if xo == 1014: return f"memset(MA({self.ea_x(w)} & ~31u), 0, 32);"
        if xo in (54, 86, 246, 278, 470, 598, 854, 982): return "/* cache/sync: nothing to do */;"
        if xo in (339, 467):
            spr = ((w >> 16) & 0x1F) | ((w >> 6) & 0x3E0)
            if xo == 339:
                if spr == 8: return f"{D} = c->lr;"
                if spr == 9: return f"{D} = c->ctr;"
                if spr == 1: return f"{D} = xer_get(c);"
                if 912 <= spr <= 919: return f"{D} = c->gqr[{spr - 912}];"
                return f"{D} = ppc_mfspr(c, {spr});"
            if spr == 8: return f"c->lr = {S};"
            if spr == 9: return f"c->ctr = {S};"
            if spr == 1: return f"xer_set(c, {S});"
            if 912 <= spr <= 919: return f"c->gqr[{spr - 912}] = {S};"
            return f"ppc_mtspr(c, {spr}, {S});"
        if xo == 371: return f"{D} = ppc_mftb(c, {1 if (((w >> 16) & 0x1F) | ((w >> 6) & 0x3E0)) == 269 else 0});"
        if xo == 83: return f"{D} = c->msr;"
        if xo == 146: return f"c->msr = {S};"
        if xo == 512: return f"c->cr[{crf}] = (u8)((c->so << 3) | (c->ov << 2) | (c->ca << 1)); c->so = c->ov = c->ca = 0;"
        raise Unimpl(f"31.{xo}")

    def op19(self, pc, w):
        xo = (w >> 1) & 0x3FF
        bt, ba, bb = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        if xo == 0: return f"c->cr[{(w >> 23) & 7}] = c->cr[{(w >> 18) & 7}];"
        ops = {33: "!({a} | {b})", 129: "{a} & !{b}", 193: "{a} ^ {b}", 225: "!({a} & {b})", 257: "{a} & {b}",
               289: "!({a} ^ {b})", 417: "{a} | !{b}", 449: "{a} | {b}"}
        if xo in ops:
            e = ops[xo].format(a=f"crb(c, {ba})", b=f"crb(c, {bb})")
            if xo == 193 and ba == bb: e = "0"
            if xo == 289 and ba == bb: e = "1"
            return f"crb_set(c, {bt}, {e});"
        if xo == 150: return "/* isync */;"
        raise Unimpl(f"19.{xo}")

    def op59(self, w):
        fd, fa, fb, fc = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        xo = (w >> 1) & 31
        a, b, c_ = F(fa), F(fb), F(fc)
        e = {18: f"{a} / {b}", 20: f"{a} - {b}", 21: f"{a} + {b}", 24: f"1.0 / {b}", 25: f"{a} * {c_}",
             28: f"fma({a}, {c_}, -{b})", 29: f"fma({a}, {c_}, {b})", 30: f"-fma({a}, {c_}, -{b})", 31: f"-fma({a}, {c_}, {b})"}.get(xo)
        if e is None: raise Unimpl(f"59.{xo}")
        return f"FS({fd}, {e});"

    def op63(self, w):
        fd, fa, fb, fc = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        xo10, xo5 = (w >> 1) & 0x3FF, (w >> 1) & 31
        a, b, c_, d = F(fa), F(fb), F(fc), F(fd)
        if xo10 == 0 or xo10 == 32: return f"cr_f(c, {(w >> 23) & 7}, {a}, {b});"
        if xo10 == 12: return f"FS({fd}, {b});"
        if xo10 == 14: return f"{FU(fd)} = fp_to_s32_bits({b}, 0);"
        if xo10 == 15: return f"{FU(fd)} = fp_to_s32_bits({b}, 1);"
        if xo10 == 40: return f"{d} = -{b};"
        if xo10 == 72: return f"{FU(fd)} = {FU(fb)};"
        if xo10 == 136: return f"{d} = -fabs({b});"
        if xo10 == 264: return f"{d} = fabs({b});"
        if xo10 == 583: return f"{FU(fd)} = 0xFFF8000000000000ull | c->fpscr;"
        if xo10 == 711: return f"c->fpscr = (u32){FU(fb)};   /* mtfsf: rounding mode is not applied to the host */"
        if xo10 in (38, 70, 134): return "/* mtfsb0/mtfsb1/mtfsfi: FPSCR bits not modelled */;"
        if xo10 == 64: return f"c->cr[{(w >> 23) & 7}] = 0;   /* mcrfs */"
        e = {18: f"{a} / {b}", 20: f"{a} - {b}", 21: f"{a} + {b}", 23: f"({a} >= -0.0 ? {c_} : {b})", 25: f"{a} * {c_}",
             26: f"1.0 / sqrt({b})", 28: f"fma({a}, {c_}, -{b})", 29: f"fma({a}, {c_}, {b})", 30: f"-fma({a}, {c_}, -{b})",
             31: f"-fma({a}, {c_}, {b})"}.get(xo5)
        if e is None: raise Unimpl(f"63.{xo10}")
        return f"{d} = {e};"

    def op4(self, w):
        fd, fa, fb, fc = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        xo10, xo6, xo5 = (w >> 1) & 0x3FF, (w >> 1) & 0x3F, (w >> 1) & 31
        if xo6 in (6, 7, 38, 39):
            ra, rb = (w >> 16) & 31, (w >> 11) & 31
            ea = R(rb) if ra == 0 else f"({R(ra)} + {R(rb)})"
            fn = "ppc_psq_l" if xo6 in (6, 38) else "ppc_psq_st"
            return f"{{ u32 ea = {ea}; {fn}(c, ea, {fd}, {(w >> 10) & 1}, {(w >> 7) & 7});" + (f" {R(ra)} = ea;" if xo6 in (38, 39) else "") + " }"
        pre = (f"{{ double a0 = {F(fa)}, a1 = {P1(fa)}, b0 = {F(fb)}, b1 = {P1(fb)}, c0 = {F(fc)}, c1 = {P1(fc)}; "
               "(void)a0; (void)a1; (void)b0; (void)b1; (void)c0; (void)c1; ")
        def out(e0, e1): return pre + f"{F(fd)} = (double)(float)({e0}); {P1(fd)} = (double)(float)({e1}); }}"
        if xo10 in (0, 32): return f"cr_f(c, {(w >> 23) & 7}, {F(fa)}, {F(fb)});"
        if xo10 in (64, 96): return f"cr_f(c, {(w >> 23) & 7}, {P1(fa)}, {P1(fb)});"
        simple = {40: ("-b0", "-b1"), 72: ("b0", "b1"), 136: ("-fabs(b0)", "-fabs(b1)"), 264: ("fabs(b0)", "fabs(b1)"),
                  528: ("a0", "b0"), 560: ("a0", "b1"), 592: ("a1", "b0"), 624: ("a1", "b1")}
        if xo10 in simple: return out(*simple[xo10])
        if xo10 == 1014:
            ra, rb = (w >> 16) & 31, (w >> 11) & 31
            return f"memset(MA({R(rb) if ra == 0 else f'({R(ra)} + {R(rb)})'} & ~31u), 0, 32);"
        ar = {10: ("a0 + b1", "c1"), 11: ("c0", "a0 + b1"), 12: ("a0 * c0", "a1 * c0"), 13: ("a0 * c1", "a1 * c1"),
              14: ("fma(a0, c0, b0)", "fma(a1, c0, b1)"), 15: ("fma(a0, c1, b0)", "fma(a1, c1, b1)"),
              18: ("a0 / b0", "a1 / b1"), 20: ("a0 - b0", "a1 - b1"), 21: ("a0 + b0", "a1 + b1"),
              23: ("a0 >= -0.0 ? c0 : b0", "a1 >= -0.0 ? c1 : b1"), 24: ("1.0 / b0", "1.0 / b1"), 25: ("a0 * c0", "a1 * c1"),
              26: ("1.0 / sqrt(b0)", "1.0 / sqrt(b1)"), 28: ("fma(a0, c0, -b0)", "fma(a1, c1, -b1)"),
              29: ("fma(a0, c0, b0)", "fma(a1, c1, b1)"), 30: ("-fma(a0, c0, -b0)", "-fma(a1, c1, -b1)"),
              31: ("-fma(a0, c0, b0)", "-fma(a1, c1, b1)")}
        if xo5 in ar: return out(*ar[xo5])
        raise Unimpl(f"4.{xo10}")

    # ---- a whole function ----
    def function(self, start, size, next_start):
        end = start + size
        dol = self.dol
        words = [(pc, dol.word(pc)) for pc in range(start, end, 4)]
        extra = sorted(self.entries_of.get(start, []))
        targets = set(a for a in self.labels if start <= a < end) | set(extra)
        switch_cases = sorted(targets)
        for pc, w in words:
            if w is None: continue
            op = w >> 26
            if op == 16 or (op == 18 and not (w & 1)):
                t = ((sx(w & 0xFFFC, 16) if op == 16 else sx(w & 0x03FFFFFC, 26)) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if start <= t < end: targets.add(t)
        # weak: the native layer replaces a guest function by defining fn_ADDR itself (rt/hle_*.c).
        # A function with extra entry points becomes one body entered through a switch; each entry
        # (the start included) is a small fn_ADDR that enters it at its label.
        if extra:
            out = [f"static void body_{start:08x}(CPU *c, int e)", "{", f"    PPC_ENTER(0x{start:08x}u);",
                   "    switch (e) { " + " ".join(f"case {i + 1}: goto L_{a:08x};" for i, a in enumerate(extra)) + " }"]
            self.stats["functions with extra entries"] += 1
            self.stats["extra entries"] += len(extra)
        else:
            out = [f"__attribute__((weak)) void fn_{start:08x}(CPU *c)", "{", f"    PPC_ENTER(0x{start:08x}u);"]
        def goto_or_tail(t, pc):
            # a branch back to an earlier instruction is a loop: it gets an interrupt point (with a budget),
            # otherwise a wait loop that makes no calls would never see the clock or a handler
            if start <= t < end: return (f"{{ PPC_LOOP(c); goto L_{t:08x}; }}" if t <= pc else f"goto L_{t:08x};")
            if t in self.callable: return f"{{ fn_{t:08x}(c); return; }}"
            self.stats["jump into another function's body"] += 1
            return f"{{ ppc_call_indirect(c, 0x{t:08x}u); return; }}"
        ended = False
        for pc, w in words:
            if pc in targets: out.append(f"L_{pc:08x}:;")
            ended = False
            if w is None:
                out.append(f"    ppc_unimpl(c, 0x{pc:08x}u, \"outside the image\"); return;"); ended = True; continue
            op = w >> 26
            lk = w & 1
            try:
                if op == 18:
                    t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                    if lk:
                        if t in self.callable: s = f"c->lr = 0x{pc + 4:08x}u; fn_{t:08x}(c);"
                        else: s = f"c->lr = 0x{pc + 4:08x}u; ppc_call_indirect(c, 0x{t:08x}u);"; self.stats["bl to a non-function"] += 1
                    else:
                        s = goto_or_tail(t, pc); ended = True
                elif op == 16 or (op == 19 and ((w >> 1) & 0x3FF) in (16, 528)):
                    bo, bi = (w >> 21) & 31, (w >> 16) & 31
                    conds, pre = [], ""
                    if not (bo & 4):
                        pre = "c->ctr--; "
                        conds.append("c->ctr == 0" if bo & 2 else "c->ctr != 0")
                    if not (bo & 0x10):
                        bit = f"(c->cr[{bi >> 2}] & {8 >> (bi & 3)})"
                        conds.append(bit if bo & 8 else f"!{bit}")
                    cond = " && ".join(conds)
                    if op == 16:
                        t = (sx(w & 0xFFFC, 16) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                        if lk:
                            act = (f"{{ c->lr = 0x{pc + 4:08x}u; fn_{t:08x}(c); }}" if t in self.callable
                                   else f"{{ c->lr = 0x{pc + 4:08x}u; ppc_call_indirect(c, 0x{t:08x}u); }}")
                        else: act = goto_or_tail(t, pc)
                    elif ((w >> 1) & 0x3FF) == 16:            # bclr
                        act = f"{{ u32 t = c->lr; c->lr = 0x{pc + 4:08x}u; ppc_call_indirect(c, t); }}" if lk else "return;"
                    else:                                       # bcctr
                        if lk: act = f"{{ c->lr = 0x{pc + 4:08x}u; ppc_call_indirect(c, c->ctr); }}"
                        elif pc in self.jump_tables or switch_cases:
                            mine = sorted(set(self.jump_tables.get(pc, switch_cases)))
                            inside = [a for a in mine if start <= a < end]
                            if len(inside) != len(mine): self.stats["switch with a case outside the function"] += 1
                            cases = " ".join(f"case 0x{a:08x}u: goto L_{a:08x};" for a in inside)
                            act = f"{{ switch (c->ctr) {{ {cases} default: ppc_call_indirect(c, c->ctr); return; }} }}"
                            self.stats["switch"] += 1
                        else:
                            act = "{ ppc_call_indirect(c, c->ctr); return; }"; self.stats["tail call through ctr"] += 1
                    s = pre + (f"if ({cond}) {act}" if cond else act)
                    if not cond and not lk: ended = True
                else:
                    s = self.insn(pc, w)
            except Unimpl as e:
                self.stats["unimplemented"] += 1
                self.stats[f"unimplemented {e}"] += 1
                s = f"ppc_unimpl(c, 0x{pc:08x}u, \"{e} (0x{w:08x})\");"
            if self.itrace and self.itrace[0] <= pc < self.itrace[1]:
                s = f"PPC_I(0x{pc:08x}u); {s}"          # co-simulation hook (PPC2C_ITRACE=lo-hi)
            out.append(f"    {s}")
        if not ended:
            if next_start is not None and end == next_start and end in self.funcs:
                out.append(f"    fn_{end:08x}(c);   /* falls through into the next function */")
            else:
                out.append(f"    ppc_unimpl(c, 0x{end:08x}u, \"ran off the end of the function\");")
        out.append("}")
        if extra:
            out.append(f"__attribute__((weak)) void fn_{start:08x}(CPU *c) {{ body_{start:08x}(c, 0); }}")
            for i, a in enumerate(extra):
                out.append(f"__attribute__((weak)) void fn_{a:08x}(CPU *c) {{ body_{start:08x}(c, {i + 1}); }}   /* entry inside fn_{start:08x} */")
        self.stats["instructions"] += len(words)
        return "\n".join(out)

def main(dol_path, analysis, outdir):
    dol = Dol(dol_path)
    rows = list(csv.DictReader(open(os.path.join(analysis, "functions.csv"))))
    funcs = {int(r["start"], 16): int(r["size"]) for r in rows}
    labels = set(int(l, 16) for l in open(os.path.join(analysis, "labels.csv")).read().split())
    tr = Translator(dol, funcs, labels)
    # PPC2C_ITRACE=80424d00-8042b000: every instruction in that range calls the co-simulation hook
    # (rt/ppc_interp.c, build with -DPPC_ITRACE). Debug only.
    tr.itrace = None
    if os.environ.get("PPC2C_ITRACE"):
        lo, hi = os.environ["PPC2C_ITRACE"].split("-")
        tr.itrace = (int(lo, 16), int(hi, 16))
    tr.jump_tables = {}
    jt_path = os.path.join(analysis, "jumptables.csv")
    if os.path.exists(jt_path):
        for r in csv.DictReader(open(jt_path)):
            tr.jump_tables[int(r["bctr"], 16)] = [int(t, 16) for t in r["targets"].split()]
    os.makedirs(outdir, exist_ok=True)
    starts = sorted(funcs)
    # extra entry points (analysis/entries.csv): addresses inside a function that are entered from outside
    tr.entries_of, entry_owner = {}, {}
    ep = os.path.join(analysis, "entries.csv")
    if os.path.exists(ep):
        for r in csv.DictReader(open(ep)):
            a, o = int(r["entry"], 16), int(r["owner"], 16)
            if o in funcs and a not in funcs:
                tr.entries_of.setdefault(o, []).append(a); entry_owner[a] = o
    tr.callable = set(funcs) | set(entry_owner)
    every = sorted(tr.callable)
    with open(os.path.join(outdir, "funcs.h"), "w") as f:
        f.write('#pragma once\n#include "ppc.h"\n')
        for s in every: f.write(f"void fn_{s:08x}(CPU *c);\n")
    nfiles = 0
    for i in range(0, len(starts), FUNCS_PER_FILE):
        chunk = starts[i:i + FUNCS_PER_FILE]
        parts = [f"// generated by tools/ppc2c.py: 0x{chunk[0]:08x}..0x{chunk[-1] + funcs[chunk[-1]]:08x}\n#include \"funcs.h\"\n\n"]
        for k, s in enumerate(chunk):
            j = i + k
            parts.append(tr.function(s, funcs[s], starts[j + 1] if j + 1 < len(starts) else None) + "\n\n")
        text = "".join(parts)
        path = os.path.join(outdir, f"recomp_{nfiles:02d}.c")
        # only rewrite a file whose content changed: make then recompiles just those
        if not os.path.exists(path) or open(path).read() != text:
            with open(path, "w") as f: f.write(text)
            tr.stats["files rewritten"] += 1
        nfiles += 1
    with open(os.path.join(outdir, "table.c"), "w") as f:
        f.write('// generated by tools/ppc2c.py: every translated function, sorted by guest address\n#include "funcs.h"\n')
        f.write("typedef struct { u32 addr; ppc_fn fn; } ppc_func_entry;\n")
        f.write(f"const unsigned ppc_func_count = {len(every)};\nconst ppc_func_entry ppc_funcs[] = {{\n")
        for s in every: f.write(f"    {{0x{s:08x}u, fn_{s:08x}}},\n")
        f.write("};\n")
    print(f"{len(starts):,} functions, {tr.stats['instructions']:,} instructions -> {nfiles} files in {outdir}")
    for k, v in sorted(tr.stats.items(), key=lambda kv: -kv[1]):
        if k != "instructions": print(f"  {k}: {v:,}")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
