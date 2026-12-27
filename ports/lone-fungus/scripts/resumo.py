#!/usr/bin/env python3
"""Resumo de captures/<tag>/medidas.log na partida: lógica/s, desenhos/s, temperatura, CPU. Uso: resumo.py <t0> <tag> [...]"""
import re,sys,statistics as S
t0=int(sys.argv[1])
for tag in sys.argv[2:]:
    L=[l for l in open(f'captures/{tag}/medidas.log',errors='replace') if 'LF_PASSO' in l and int(re.match(r't=(\d+)',l)[1])>=t0]
    g=lambda k:[float(m[1]) for l in L if (m:=re.search(k,l))]
    d=sorted(g(r'desenhos/s=([\d.]+)')); q=len(d)//10
    print(f"{tag:14} n={len(d)} logica={S.mean(g(r'logica/s=([\d.]+)')):.1f} desenhos: media={S.mean(d):.1f} mediana={S.median(d):.1f} p10={d[q]:.1f} max={d[-1]:.1f} temp={S.mean(g(r'temp:(\d+)')):.0f} cpu={S.mean(g(r'cpu:(\d+)')):.0f}")
