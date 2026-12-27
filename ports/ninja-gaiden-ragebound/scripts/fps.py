#!/usr/bin/env python3
"""q/s a partir das linhas NVN_PROFILE (média por 60 quadros). Uso: fps.py log.txt"""
import re, sys, collections
t = 0.0; win = collections.OrderedDict()
for l in open(sys.argv[1], errors="replace"):
    m = re.match(r"NVN_PROFILE frame=(\d+) count=(\d+) elapsed-ms=([\d.]+)", l)
    if not m: continue
    f, n, ms = int(m[1]), int(m[2]), float(m[3]); t += n * ms / 1000
    w = win.setdefault(int(t // 30) * 30, [0, 0.0, 0.0]); w[0] += n; w[1] += n * ms / 1000; w[2] = max(w[2], ms)
for k, (n, s, worst) in win.items():
    print(f"{k:4d}s  {n / s:5.1f} q/s  pior bloco de 60: {1000 / worst:5.1f} q/s")
