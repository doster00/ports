#!/usr/bin/env python3
"""f5-libdeps.py SYSROOT BIN — árvore de NEEDED (só do sysroot) das bibliotecas não-básicas do binário."""
import subprocess, sys, os
S, B = sys.argv[1], sys.argv[2]
L = [S + "/usr/lib/aarch64-linux-gnu", S + "/lib/aarch64-linux-gnu"]
BASE = {"libc.so.6", "libm.so.6", "libstdc++.so.6", "libgcc_s.so.1", "ld-linux-aarch64.so.1", "libdl.so.2", "libpthread.so.0", "librt.so.1"}
def needed(p):
    out = subprocess.run(["aarch64-linux-gnu-readelf", "-d", p], capture_output=True, text=True).stdout
    return [l.split("[")[-1].rstrip("]") for l in out.splitlines() if "NEEDED" in l]
def find(n):
    for d in L:
        if os.path.exists(d + "/" + n): return os.path.realpath(d + "/" + n)
seen = {}
def walk(n, depth, parent):
    if n in BASE or n in seen: return
    p = find(n); seen[n] = (p, os.path.getsize(p) if p else 0, parent)
    if p:
        for m in needed(p): walk(m, depth + 1, n)
for top in needed(B): walk(top, 0, "BIN")
tot = 0
for n, (p, sz, par) in sorted(seen.items()):
    tot += sz; print("%-34s %8d KiB  <- %s" % (n, sz // 1024, par))
print("total %d bibliotecas, %.1f MiB" % (len(seen), tot / 2**20))
