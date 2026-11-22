#!/usr/bin/env python3
"""Inventory of a GameCube/Wii DOL: sections, entry point, code size, rough function count,
SDK library version strings. Read-only; prints a summary, not the contents."""
import re, struct, sys

def main(path):
    d = open(path, "rb").read()
    offs = struct.unpack_from(">18I", d, 0x00)
    addrs = struct.unpack_from(">18I", d, 0x48)
    sizes = struct.unpack_from(">18I", d, 0x90)
    bss_addr, bss_size, entry = struct.unpack_from(">3I", d, 0xD8)
    print(f"file {len(d):,} bytes, entry 0x{entry:08x}, bss 0x{bss_addr:08x} +0x{bss_size:x} ({bss_size/1e6:.1f} MB)")
    text_total = data_total = 0
    blr = bl = mflr = 0
    insn_hist = {}
    for i in range(18):
        if not sizes[i]:
            continue
        kind = "text" if i < 7 else "data"
        print(f"  {kind}{i if i < 7 else i - 7}: 0x{addrs[i]:08x}..0x{addrs[i]+sizes[i]:08x} {sizes[i]:>10,} bytes (file 0x{offs[i]:x})")
        if i < 7:
            text_total += sizes[i]
            sec = d[offs[i]:offs[i] + sizes[i]]
            for k in range(0, len(sec) - 3, 4):
                w = struct.unpack_from(">I", sec, k)[0]
                if w == 0x4E800020: blr += 1
                elif w == 0x7C0802A6: mflr += 1
                op = w >> 26
                if op == 18 and (w & 1): bl += 1
                insn_hist[op] = insn_hist.get(op, 0) + 1
        else:
            data_total += sizes[i]
    print(f"code {text_total:,} bytes = {text_total//4:,} instructions; data {data_total:,} bytes")
    print(f"blr {blr:,} (upper bound of functions), mflr prologues {mflr:,}, bl calls {bl:,}")
    # opcodes that matter for a recompiler: paired singles (4), fp (59, 63), system (31 has mfspr etc.)
    names = {4: "paired-single (op 4)", 56: "psq_l", 57: "psq_lu", 60: "psq_st", 61: "psq_stu", 59: "fp single (59)", 63: "fp double (63)", 17: "sc"}
    for op, n in names.items():
        if insn_hist.get(op):
            print(f"  {n}: {insn_hist[op]:,}")
    # SDK library banners look like "<< RVL_SDK - OS \trelease build: Mmm dd yyyy hh:mm:ss (0x4302_145) >>"
    libs = sorted(set(m.decode("ascii", "replace") for m in re.findall(rb"<< ([A-Za-z0-9_ ./-]{3,40}?)\s+(?:\t)?(?:release|debug) build", d)))
    dates = sorted(set(m.decode() for m in re.findall(rb"build: ([A-Z][a-z]{2} [ 0-9]\d \d{4})", d)))
    comp = sorted(set(m.decode() for m in re.findall(rb"\(0x(\d{4}_\d{2,3})\)", d)))
    print(f"SDK libraries ({len(libs)}): " + ", ".join(libs))
    print("build dates:", ", ".join(dates))
    print("compiler ids:", ", ".join(comp))
    for key in (b"MetroTRK", b"Metrowerks", b"NintendoWare", b"RSO", b".rel", b".rso", b"Mobiclip", b"THP", b"OpenAL", b"FMOD", b"Bink", b"zlib", b"LZO", b"Lua", b"Havok"):
        n = d.count(key)
        if n:
            print(f"  mentions {key.decode()}: {n}")

if __name__ == "__main__":
    main(sys.argv[1])
