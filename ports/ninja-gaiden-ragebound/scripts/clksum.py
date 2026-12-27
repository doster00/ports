#!/usr/bin/env python3
"""Resumo por minuto de parede: q/s (NVN_PROFILE), temperatura, GPU/CPU MHz, RSS. Uso: clksum.py test.log rss.log"""
import re, sys, collections
log, rss = sys.argv[1], sys.argv[2]
# NVN_PROFILE não tem hora; o rss.log tem. Alinhamos pelo tempo acumulado de quadros a partir do primeiro perfil.
frames = []
for l in open(log, errors="replace"):
    m = re.match(r"NVN_PROFILE frame=(\d+) count=(\d+) elapsed-ms=([\d.]+)", l)
    if m: frames.append((int(m[2]), float(m[3])))
for l in open(log, errors="replace"):
    if l.startswith("CLOCKS"): print(l.strip())
rows = [dict(kv.split("=") for kv in l.split()[1:]) | {"t": int(l.split()[0])} for l in open(rss) if "temp=" in l]
t0 = rows[0]["t"]; lastt = rows[-1]["t"]
# fim do log = fim dos quadros; tempo acumulado conta para trás a partir do último registro com RSS>0
alive = [r for r in rows if int(r["rss_kb"]) > 0]; tend = alive[-1]["t"] if alive else lastt
tot = sum(n * ms / 1000 for n, ms in frames); t = tend - tot
win = collections.defaultdict(lambda: [0, 0.0])
for n, ms in frames:
    k = int((t - t0) // 60) * 60; win[k][0] += n; win[k][1] += n * ms / 1000; t += n * ms / 1000
th = collections.defaultdict(list)
for r in rows: th[(r["t"] - t0) // 60 * 60].append(r)
print("  min   q/s  temp°C(máx)  GPU MHz(mín-máx)  CPU MHz  RSS MB")
for k in sorted(th):
    rs = th[k]; n, s = win.get(k, [0, 0])
    g = [int(r["gpu"]) // 1000000 for r in rs]; c = [int(r["cpu"]) // 1000 for r in rs]
    print(f"{k:5d} {n / s if s else 0:5.1f}  {max(int(r['temp']) for r in rs) / 1000:6.1f}      {min(g)}-{max(g):<8}  {min(c)}-{max(c)}  {max(int(r['rss_kb']) for r in rs) // 1024}")
print("MEMAVAIL_MIN_MB", int(rows[-1]["memavail_min_kb"]) // 1024, " STOP:", sum(1 for l in open(log, errors='replace') if l.startswith("STOP")))
