#!/usr/bin/env python3
"""Mapeia slots da tabela NVN do main (preenchida por getProcAddress em sequência) para nomes.
Lê build/dis/slots.txt (objdump do carregador NVN do jogo) e build/dis/main.bin. Saída: build/nvn_slots.txt"""
import re
main = open('build/dis/main.bin', 'rb').read()
cur = {}
name = None
out = []
for line in open('build/dis/slots.txt'):
    m = re.search(r'adrp\s+(x\d+), 0x([0-9a-f]+)', line)
    if m: cur[m.group(1)] = int(m.group(2), 16); continue
    m = re.search(r'add\s+x1, x1, #0x([0-9a-f]+)', line)
    if m and 'x1' in cur:
        o = cur['x1'] + int(m.group(1), 16); name = main[o:o + 80].split(b'\0')[0].decode('ascii', 'replace'); continue
    m = re.search(r'str\s+x0, \[(x\d+), #(\d+)\]', line)
    if m and name and m.group(1) in cur:
        out.append((cur[m.group(1)] + int(m.group(2)), name)); name = None
open('build/nvn_slots.txt', 'w').write(''.join(f'{a:#x} {n}\n' for a, n in out))
print(len(out), 'slots')
