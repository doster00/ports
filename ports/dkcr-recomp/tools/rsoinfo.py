#!/usr/bin/env python3
"""Inventory of RSO modules (the Wii SDK's relocatable shared objects) and of the .sel symbol file.
Prints, per file: sections (offset, size, executable), prolog/epilog/unresolved entry points, counts of
internal and external relocations by type, exported and imported symbols (a few names).
rsoinfo.py <file.rso|file.sel>..."""
import collections, struct, sys

RELOC = {1: "ADDR32", 2: "ADDR24", 3: "ADDR16", 4: "ADDR16_LO", 5: "ADDR16_HI", 6: "ADDR16_HA", 7: "ADDR14",
         10: "REL24", 11: "REL14"}

def cstr(d, off):
    e = d.find(b"\0", off)
    return d[off:e if e >= 0 else off + 64].decode("ascii", "replace")

def info(path):
    d = open(path, "rb").read()
    (nxt, prv, nsec, secoff, nameoff, namesize, version, bss) = struct.unpack_from(">8I", d, 0)
    psec, esec, usec, bsec = struct.unpack_from(">4B", d, 0x20)
    prolog, epilog, unresolved = struct.unpack_from(">3I", d, 0x24)
    (irel, irelsz, xrel, xrelsz, exp, expsz, expnames, imp, impsz, impnames) = struct.unpack_from(">10I", d, 0x30)
    name = cstr(d, nameoff)[:namesize] if nameoff < len(d) else "?"
    print(f"== {path.replace(chr(92), '/').split('/')[-1]}: {len(d):,} bytes, name '{name}', version {version}, {nsec} sections, bss {bss:,}")
    ok = secoff + 8 * nsec <= len(d) and nsec < 64
    if not ok:
        print("   header does not look like an RSO (section table out of range)"); return
    code = 0
    for i in range(nsec):
        off, size = struct.unpack_from(">II", d, secoff + 8 * i)
        if size:
            ex = off & 1
            if ex: code += size
            print(f"   section {i:2}: offset 0x{off & ~1:06x} size {size:>8,} {'exec' if ex else ''}")
    print(f"   prolog {psec}:0x{prolog:x}  epilog {esec}:0x{epilog:x}  unresolved {usec}:0x{unresolved:x}  bss section {bsec}; code {code:,} bytes")
    for label, off, size in (("internal", irel, irelsz), ("external", xrel, xrelsz)):
        types = collections.Counter()
        for k in range(0, size - 11, 12):
            o, inf, add = struct.unpack_from(">III", d, off + k)
            types[RELOC.get(inf & 0xFF, f"type{inf & 0xFF}")] += 1
        print(f"   {label} relocations: {size // 12:,}  " + ", ".join(f"{t} {n:,}" for t, n in types.most_common()))
    nexp, nimp = expsz // 16, impsz // 12
    en = [cstr(d, expnames + struct.unpack_from(">I", d, exp + 16 * i)[0]) for i in range(min(nexp, 4))]
    im = [cstr(d, impnames + struct.unpack_from(">I", d, imp + 12 * i)[0]) for i in range(min(nimp, 4))]
    print(f"   exports {nexp:,} (e.g. {', '.join(en)})")
    print(f"   imports {nimp:,} (e.g. {', '.join(im)})")

for p in sys.argv[1:]:
    info(p)
