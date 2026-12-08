#!/usr/bin/env python3
"""Tabela nome->função do NVN dentro do sdk (pares de ponteiros relocados: nome, função). Uso: nvn_sdk_table.py gamedata/nso [filtro]"""
import struct, sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
import nsosyms
img, info = nsosyms.load_image(sys.argv[1], 'sdk')
t = nsosyms.dynamic(img); rela, sz = t[7][0], t[8][0]
rel = {}
for i in range(0, sz, 24):
    off, inf, add = struct.unpack_from('<QQq', img, rela + i)
    if inf & 0xffffffff == 1027: rel[off] = add
def cstr(a):
    if a <= 0 or a >= len(img): return None
    e = img.find(b'\0', a, a + 80)
    s = img[a:e]
    return s.decode() if e > a and s.startswith(b'nvn') and s.isascii() else None
out = {}
for off, add in rel.items():
    n = cstr(add)
    if n and off + 8 in rel and rel[off + 8] < info['segments']['rodata']['mem_offset']:
        out.setdefault(n, rel[off + 8])
flt = sys.argv[2] if len(sys.argv) > 2 else ''
for n in sorted(out):
    if flt in n: print(f"{out[n]:#08x} {n}")
print(len(out), file=sys.stderr)
