#!/usr/bin/env python3
"""Compares a remote 'size path' listing of the installed data folder with the local extraction.
usage: verify-install.py <remote-listing.txt> <local data dir> <local obb>"""
import os
import sys

remote = {}
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    line = line.rstrip('\n')
    if line.startswith('OBB ') or line.startswith('GD '):
        print(line)
        continue
    size, _, path = line.partition(' ')
    if size.isdigit():
        remote[path] = int(size)
root = sys.argv[2]
local = {}
for d, _, files in os.walk(root):
    for f in files:
        full = os.path.join(d, f)
        local[os.path.relpath(full, root).replace(os.sep, '/')] = os.path.getsize(full)


def skipped(p):
    return p.endswith('.binprog') or (p.endswith('.txt') and '/' not in p and p != 'age_gate.txt')


miss = [p for p in local if p not in remote and not skipped(p)]
diff = [p for p in local if p in remote and remote[p] != local[p]]
extra = [p for p in remote if p not in local]
print('local', len(local), 'remoto', len(remote))
print('faltando:', len(miss), miss[:10])
print('tamanho diferente:', len(diff), [(p, local[p], remote[p]) for p in diff[:10]])
print('so no aparelho:', len(extra), extra[:12])
print('OBB local', os.path.getsize(sys.argv[3]))
