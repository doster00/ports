#!/usr/bin/env python3
"""Resume o UA_HITCH_TRACE de um log.txt do ua_host.

Uso: hitchsum.py log.txt [ms_min]
Agrupa as amostras de cada quadro longo pelo metodo gerenciado mais interno (M:/W:) e pelo topo nativo (pc).
"""
import re, sys, collections

path = sys.argv[1]
mmin = int(sys.argv[2]) if len(sys.argv) > 2 else 60
samples, frames = [], []
inner = collections.Counter(); innerms = collections.Counter()
pcs = collections.Counter(); chains = collections.Counter()
for line in open(path, encoding="utf-8", errors="replace"):
    if not line.startswith("[hitch-sample]"):
        continue
    m = re.match(r"\[hitch-sample\] frame of (\d+) ms, (\d+) samples", line)
    if m:
        ms = int(m.group(1))
        if ms >= mmin:
            frames.append((ms, list(samples)))
        samples = []
        continue
    m = re.match(r"\[hitch-sample\] \+(\d+) UnityMain pc (\S+)(?: lr \S+)? \| (.*)", line)
    if m:
        samples.append((m.group(2), m.group(3).split()))

for ms, ss in frames:
    for pc, st in ss:
        managed = [s for s in st if s.startswith(("M:", "W:"))]
        key = managed[0] if managed else "(nativo) " + pc.split("+")[0]
        inner[key] += 1
        innerms[key] += ms / max(1, len(ss))
        pcs[pc.split("+")[0] if "+" in pc else pc] += 1
        chains[" < ".join(dict.fromkeys(managed[:4]))] += 1

print(f"quadros >= {mmin} ms: {len(frames)}, soma {sum(f[0] for f in frames)} ms")
print("\n== metodo gerenciado mais interno (amostras, ms atribuidos) ==")
for k, n in inner.most_common(40):
    print(f"{n:5d} {innerms[k]:8.0f}  {k}")
print("\n== topo nativo (pc) ==")
for k, n in pcs.most_common(15):
    print(f"{n:5d}  {k}")
print("\n== cadeias gerenciadas (4 primeiras) ==")
for k, n in chains.most_common(30):
    print(f"{n:5d}  {k[:300]}")
