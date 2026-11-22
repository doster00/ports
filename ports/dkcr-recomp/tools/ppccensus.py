#!/usr/bin/env python3
"""Instruction census of the mapped functions: which PowerPC/Gekko instructions the translator must
implement, and how often. Also says what the bytes outside every function are (zero padding or not)
and which special-purpose registers the code touches (mfspr/mtspr), i.e. the hardware it expects."""
import collections, csv, struct, sys
sys.path.insert(0, __import__("os").path.dirname(__file__))
from ppcmap import Dol

PRIMARY = {7: "mulli", 8: "subfic", 10: "cmpli", 11: "cmpi", 12: "addic", 13: "addic.", 14: "addi", 15: "addis",
           16: "bc", 17: "sc", 18: "b", 20: "rlwimi", 21: "rlwinm", 23: "rlwnm", 24: "ori", 25: "oris", 26: "xori",
           27: "xoris", 28: "andi.", 29: "andis.", 32: "lwz", 33: "lwzu", 34: "lbz", 35: "lbzu", 36: "stw", 37: "stwu",
           38: "stb", 39: "stbu", 40: "lhz", 41: "lhzu", 42: "lha", 43: "lhau", 44: "sth", 45: "sthu", 46: "lmw",
           47: "stmw", 48: "lfs", 49: "lfsu", 50: "lfd", 51: "lfdu", 52: "stfs", 53: "stfsu", 54: "stfd", 55: "stfdu",
           56: "psq_l", 57: "psq_lu", 60: "psq_st", 61: "psq_stu"}
X31 = {0: "cmp", 8: "subfc", 10: "addc", 11: "mulhwu", 19: "mfcr", 20: "lwarx", 23: "lwzx", 24: "slw", 26: "cntlzw",
       28: "and", 32: "cmpl", 40: "subf", 54: "dcbst", 55: "lwzux", 60: "andc", 75: "mulhw", 83: "mfmsr", 86: "dcbf",
       87: "lbzx", 104: "neg", 119: "lbzux", 124: "nor", 136: "subfe", 138: "adde", 144: "mtcrf", 146: "mtmsr",
       150: "stwcx.", 151: "stwx", 183: "stwux", 200: "subfze", 202: "addze", 210: "mtsr", 215: "stbx", 232: "subfme",
       234: "addme", 235: "mullw", 246: "dcbtst", 247: "stbux", 266: "add", 278: "dcbt", 279: "lhzx", 284: "eqv",
       306: "tlbie", 311: "lhzux", 316: "xor", 339: "mfspr", 343: "lhax", 371: "mftb", 375: "lhaux", 407: "sthx",
       412: "orc", 439: "sthux", 444: "or", 459: "divwu", 467: "mtspr", 470: "dcbi", 476: "nand", 491: "divw",
       512: "mcrxr", 534: "lwbrx", 535: "lfsx", 536: "srw", 567: "lfsux", 595: "mfsr", 597: "lswi", 598: "sync",
       599: "lfdx", 631: "lfdux", 662: "stwbrx", 663: "stfsx", 695: "stfsux", 725: "stswi", 727: "stfdx",
       759: "stfdux", 790: "lhbrx", 792: "sraw", 824: "srawi", 854: "eieio", 918: "sthbrx", 922: "extsh",
       954: "extsb", 982: "icbi", 983: "stfiwx", 1014: "dcbz"}
X19 = {0: "mcrf", 16: "bclr", 33: "crnor", 50: "rfi", 129: "crandc", 150: "isync", 193: "crxor", 225: "crnand",
       257: "crand", 289: "creqv", 417: "crorc", 449: "cror", 528: "bcctr"}
X59 = {18: "fdivs", 20: "fsubs", 21: "fadds", 24: "fres", 25: "fmuls", 28: "fmsubs", 29: "fmadds", 30: "fnmsubs", 31: "fnmadds"}
X63A = {18: "fdiv", 20: "fsub", 21: "fadd", 23: "fsel", 25: "fmul", 26: "frsqrte", 28: "fmsub", 29: "fmadd", 30: "fnmsub", 31: "fnmadd"}
X63 = {0: "fcmpu", 12: "frsp", 14: "fctiw", 15: "fctiwz", 32: "fcmpo", 38: "mtfsb1", 40: "fneg", 64: "mcrfs", 70: "mtfsb0",
       72: "fmr", 134: "mtfsfi", 136: "fnabs", 264: "fabs", 583: "mffs", 711: "mtfsf"}
X4A = {10: "ps_sum0", 11: "ps_sum1", 12: "ps_muls0", 13: "ps_muls1", 14: "ps_madds0", 15: "ps_madds1", 18: "ps_div",
       20: "ps_sub", 21: "ps_add", 23: "ps_sel", 24: "ps_res", 25: "ps_mul", 26: "ps_rsqrte", 28: "ps_msub",
       29: "ps_madd", 30: "ps_nmsub", 31: "ps_nmadd"}
X4 = {0: "ps_cmpu0", 32: "ps_cmpo0", 40: "ps_neg", 64: "ps_cmpu1", 72: "ps_mr", 96: "ps_cmpo1", 136: "ps_nabs",
      264: "ps_abs", 528: "ps_merge00", 560: "ps_merge01", 592: "ps_merge10", 624: "ps_merge11", 1014: "dcbz_l"}
X4I = {6: "psq_lx", 7: "psq_stx", 38: "psq_lux", 39: "psq_stux"}

def name(w):
    op = w >> 26
    if op in PRIMARY: return PRIMARY[op]
    xo10 = (w >> 1) & 0x3FF
    if op == 31: return X31.get(xo10) or X31.get(xo10 & 0x1FF) or f"?31.{xo10}"
    if op == 19: return X19.get(xo10, f"?19.{xo10}")
    if op == 59: return X59.get((w >> 1) & 0x1F, f"?59.{(w >> 1) & 0x1F}")
    if op == 63: return X63.get(xo10) or X63A.get((w >> 1) & 0x1F) or f"?63.{xo10}"
    if op == 4:
        return X4.get(xo10) or X4I.get((w >> 1) & 0x3F) or X4A.get((w >> 1) & 0x1F) or f"?4.{xo10}"
    return f"?op{op}"

def main(dol_path, functions_csv):
    dol = Dol(dol_path)
    funcs = [(int(r["start"], 16), int(r["size"])) for r in csv.DictReader(open(functions_csv))]
    hist, sprs, unknown_at = collections.Counter(), collections.Counter(), {}
    covered = set()
    for start, size in funcs:
        for a in range(start, start + size, 4):
            if a in covered: continue
            covered.add(a)
            w = dol.word(a)
            if w is None: continue
            n = name(w)
            hist[n] += 1
            if n.startswith("?"): unknown_at.setdefault(n, a)
            if n in ("mfspr", "mtspr"):
                spr = ((w >> 16) & 0x1F) | ((w >> 6) & 0x3E0)
                sprs[(n, spr)] += 1
    zero = nonzero = 0
    for base, sec in dol.text:
        for k in range(0, len(sec) - 3, 4):
            if base + k not in covered:
                if struct.unpack_from(">I", sec, k)[0] == 0: zero += 4
                else: nonzero += 4
    total = sum(hist.values())
    print(f"{total:,} instructions in functions; outside functions: {zero:,} zero bytes, {nonzero:,} non-zero bytes")
    print(f"distinct instructions: {len(hist)}")
    groups = {"unknown": [n for n in hist if n.startswith("?")],
              "paired single": [n for n in hist if n.startswith("ps") ],
              "system": [n for n in hist if n in ("mfspr", "mtspr", "mfmsr", "mtmsr", "rfi", "sc", "mftb", "mtsr", "mfsr", "tlbie", "isync", "sync", "eieio", "dcbz", "dcbz_l", "dcbf", "dcbi", "dcbst", "dcbt", "dcbtst", "icbi", "lwarx", "stwcx.")]}
    for g, names in groups.items():
        print(f"{g}: " + (", ".join(f"{n} {hist[n]:,}" for n in sorted(names, key=lambda n: -hist[n])) or "none"))
    for n, a in sorted(unknown_at.items()):
        print(f"  first {n} at 0x{a:08x} = 0x{dol.word(a):08x}")
    spr_names = {1: "XER", 8: "LR", 9: "CTR", 18: "DSISR", 19: "DAR", 22: "DEC", 26: "SRR0", 27: "SRR1", 272: "SPRG0", 273: "SPRG1",
                 274: "SPRG2", 275: "SPRG3", 282: "EAR", 287: "PVR", 912: "GQR0", 913: "GQR1", 914: "GQR2", 915: "GQR3", 916: "GQR4",
                 917: "GQR5", 918: "GQR6", 919: "GQR7", 920: "HID2", 921: "WPAR", 922: "DMAU", 923: "DMAL", 1008: "HID0", 1009: "HID1",
                 1010: "IABR", 1011: "HID4", 1013: "DABR", 1017: "L2CR", 1019: "ICTC", 1020: "THRM1", 1021: "THRM2", 1022: "THRM3"}
    agg = collections.Counter()
    for (n, spr), c in sprs.items():
        nm = spr_names.get(spr) or ("IBAT/DBAT" if 528 <= spr <= 575 else "PMC/MMCR" if 936 <= spr <= 959 else f"spr{spr}")
        agg[(n, nm)] += c
    print("special registers: " + ", ".join(f"{n} {nm} {c:,}" for (n, nm), c in sorted(agg.items(), key=lambda kv: -kv[1]) if nm not in ("LR", "CTR")))
    print("top 25: " + ", ".join(f"{n} {c:,}" for n, c in hist.most_common(25)))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
