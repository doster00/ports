#!/usr/bin/env python3
"""Lista opcodes Maxwell (texto !!SPA embutido pelo GLSLC) dos .NVN de uma pasta PROGRAMS.
Uso: python -I nvn_opstats.py <pasta PROGRAMS>"""
import re, glob, collections, os, sys
root = sys.argv[1]
ops = collections.Counter(); sem = []
for f in sorted(glob.glob(os.path.join(root, '*.[Nn][Vv][Nn]'))):
    d = open(f, 'rb').read()
    txt = b'\n'.join(m.group() for m in re.finditer(rb'[\x20-\x7e\t]{5,}', d)).decode()
    if '!!SPA' not in txt: sem.append(os.path.basename(f)); continue
    for l in txt.splitlines():
        m = re.match(r'\s*(?:@!?P\w+\s+)?([A-Z][A-Z0-9]*)(?:\.[A-Z0-9.]+)?\s', l)
        if m and '# [' in l: ops[m.group(1)] += 1
print(len(ops), 'opcodes:', ' '.join(f'{k}:{v}' for k, v in ops.most_common()))
print('sem disassembly:', sem)
