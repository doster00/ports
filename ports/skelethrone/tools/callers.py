# Lista quais entradas de CODE chamam uma função (pela cadeia de ocorrências do FUNC, bytecode 17).
# Uso: python callers.py data.win texturegroup_load [outra_funcao ...]
import struct
import sys

path = sys.argv[1]
wanted = set(sys.argv[2:])
d = open(path, 'rb').read()
pos = 8
ch = {}
while pos < len(d):
    n = d[pos:pos + 4].decode()
    sz = struct.unpack_from('<I', d, pos + 4)[0]
    ch[n] = (pos + 8, sz)
    pos += 8 + sz


def gstr(ptr):  # ponteiro STRG aponta para o texto; u32 de tamanho 4 bytes antes
    ln = struct.unpack_from('<I', d, ptr - 4)[0]
    return d[ptr:ptr + ln].decode('utf-8', 'replace')


# CODE: lista de ponteiros para entradas {name, length, u16 locals, u16 args, i32 rel_bytecode, u32 offset}
o, _ = ch['CODE']
cnt = struct.unpack_from('<I', d, o)[0]
codes = []
for p in struct.unpack_from('<%dI' % cnt, d, o + 4):
    name_ptr, length, _loc, _args, rel, off = struct.unpack_from('<IIHHiI', d, p)
    start = p + 12 + rel  # rel é relativo ao próprio campo
    codes.append((start, start + length, gstr(name_ptr), off))
codes.sort()

# FUNC: u32 count, entradas {name, occurrences, first_address}
o, _ = ch['FUNC']
fcnt = struct.unpack_from('<I', d, o)[0]
import bisect
starts = [c[0] for c in codes]
for i in range(fcnt):
    name_ptr, occ, first = struct.unpack_from('<III', d, o + 4 + i * 12)
    name = gstr(name_ptr)
    if name not in wanted:
        continue
    print('==', name, 'ocorrências', occ)
    addr = first
    seen = {}
    for _ in range(occ):
        k = bisect.bisect_right(starts, addr) - 1
        cname = codes[k][2] if k >= 0 and addr < codes[k][1] else '?'
        seen[cname] = seen.get(cname, 0) + 1
        # first_address aponta para o operando do call; ele guarda a distância até a próxima ocorrência (27 bits baixos)
        nxt = struct.unpack_from('<I', d, addr)[0] & 0x07FFFFFF
        addr += nxt
    for k, v in sorted(seen.items()):
        print('  ', v, k)
