"""strref.py <guest_dir> <off...> : para cada offset do main.text, desmonta ±0x200 e mostra strings de .rodata referenciadas (adrp+add/ldr)."""
import sys, struct, re, json
from pathlib import Path
g = Path(sys.argv[1])
text = (g / "main.text.seg").read_bytes(); ro = (g / "main.rodata.seg").read_bytes(); data = (g / "main.data.seg").read_bytes()
rep = json.loads((g / "prepare-report.json").read_text())
# offsets de segmento relativos à base do main
segs = {}
for row in rep.get("segments", rep.get("rows", [])):
    pass
RO_OFF = 0x4164000; DATA_OFF = 0x5529000
def cstr(addr):
    if RO_OFF <= addr < RO_OFF + len(ro):
        b = ro[addr - RO_OFF: addr - RO_OFF + 120]
        s = b.split(b"\0")[0]
        if len(s) >= 4 and all(32 <= c < 127 for c in s): return s.decode()
    return None
def scan(lo, hi):
    out = []
    regs = {}
    for pc in range(lo, hi, 4):
        w = struct.unpack_from("<I", text, pc)[0]
        if (w & 0x9f000000) == 0x90000000:  # adrp
            rd = w & 31; immlo = (w >> 29) & 3; immhi = (w >> 5) & 0x7ffff
            imm = ((immhi << 2) | immlo); imm = imm - (1 << 21) if imm & (1 << 20) else imm
            regs[rd] = ((pc & ~0xfff) + (imm << 12))
        elif (w & 0xffc00000) == 0x91000000:  # add imm
            rd = w & 31; rn = (w >> 5) & 31; imm = (w >> 10) & 0xfff
            if rn in regs:
                a = regs[rn] + imm; s = cstr(a)
                if s: out.append((pc, s))
    return out
for o in sys.argv[2:]:
    off = int(o, 16)
    res = scan(max(0, off - 0x400), off + 0x200)
    print(f"== {off:#x}")
    for pc, s in res[-12:]: print(f"   {pc:#x}  {s[:100]}")
