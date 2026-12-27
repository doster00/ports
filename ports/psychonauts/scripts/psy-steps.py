#!/usr/bin/env python3
"""psy-steps.py LOG — média do 'frame split' por passo do PSYNX_LUA_AT de vários passos (v18+).
Cada passo começa na linha 'lua at present N: chunk'; a 1.ª linha de frame split depois dele é descartada
(mistura o passo anterior). Saída: passo, chunk resumido, n, ms/quadro, jogo CPU, render CPU, swap."""
import re, sys
steps = []; cur = None
pat = re.compile(r"frame split: ([\d.]+) ms a frame; game thread ([\d.]+) ms CPU, ([\d.]+) ms waiting.*?\(([\d.]+) ms CPU\), ([\d.]+) ms of it in swap")
for line in open(sys.argv[1], errors="replace"):
    m = re.match(r"lua at present (\d+): (?!lua_dostring)(.*)", line)
    if m:
        cur = {"at": int(m.group(1)), "chunk": m.group(2).strip(), "rows": [], "skip": 1}; steps.append(cur); continue
    m = re.match(r"small parts: limit ([\d./ ,a-z]+?) at present (\d+)", line)
    if m: cur = {"at": int(m.group(2)), "chunk": "corte %s" % m.group(1), "rows": [], "skip": 1}; steps.append(cur); continue
    m = pat.search(line)
    if m and cur:
        if cur["skip"]: cur["skip"] -= 1; continue
        cur["rows"].append([float(x) for x in m.groups()])
def short(c):
    names = re.findall(r"DebugHookVars\((\d),'(\w+)'", c)
    return " ".join(("~" if mode == "2" else "=") + n for mode, n in names) or c[:40]
print("%6s %-58s %2s %7s %7s %6s %6s %6s" % ("pres", "passo", "n", "quadro", "jogo", "espera", "rendCPU", "swap"))
for s in steps:
    r = s["rows"]
    if not r: print("%6d %-58s  0" % (s["at"], short(s["chunk"])[:58])); continue
    avg = [sum(x[i] for x in r) / len(r) for i in range(5)]
    print("%6d %-58s %2d %7.1f %7.1f %6.1f %6.1f %6.1f" % (s["at"], short(s["chunk"])[:58], len(r), *avg))
