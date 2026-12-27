#!/usr/bin/env python3
"""WSL: hitchgfx.py <log.txt> [n]: ultimas n travadas do UA_HITCH_TRACE, amostras das threads com nomes nativos do libunity (simbolos do 2019.4.32f1)
e, para o libmali/ua_host, o endereco. UA_HITCH_THREADS=UnityMain,UnityGfxDeviceW. Copie antes o libunity.sym.so para ~/gk/so-libunity.sym.so"""
import re, sys, subprocess, os, collections
S = os.path.expanduser('~/gk/so-libunity.sym.so'); H = '/mnt/d/Projetos/ports/souldiers/build/ua_host.debug'; memo = {}
def nm(lib, a):
    k = (lib, a)
    if k not in memo:
        f = {'libunity.so': S, 'ua_host': H}.get(lib)
        memo[k] = subprocess.run(['addr2line', '-C', '-f', '-e', f, hex(int(a, 16) & ~1)], capture_output=True, text=True).stdout.split('\n')[0].split('(')[0][:46] if f else lib[:9] + a[-6:]
    return memo[k]
L = open(sys.argv[1], encoding='utf8', errors='replace').read().split('\n'); n = int(sys.argv[2]) if len(sys.argv) > 2 else 8
fr = []; b = []
for l in L:
    m = re.match(r'\[hitch-sample\] frame of (\d+)', l)
    if m: fr.append((int(m[1]), b)); b = []
    elif l.startswith('[hitch-sample] +') and 'UnityGfxDeviceW' in l: b.append(l)
for ms, b in fr[-n:]:
    print('#####', ms, len(b), 'amostras; sem resposta (D):', sum('no answer' in l for l in b))
    c = collections.Counter()
    for l in b:
        if 'no answer' in l: continue
        x = [nm(*q) for q in re.findall(r'(lib[\w.+-]+\.so[.\d]*|ua_host)\+(0x[0-9a-f]+)', l)]
        c[' < '.join(x[:11])] += 1
    for t, k in c.most_common(7): print('  %3d %s' % (k, t))
