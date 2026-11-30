# Desmontador mínimo de bytecode GameMaker 17 (só leitura) para achar a lógica de uma entrada de CODE.
# Uso: python disasm.py data.win <nome_ou_trecho_da_entrada> [...]
import bisect
import struct
import sys

path = sys.argv[1]
targets = sys.argv[2:]
d = open(path, 'rb').read()
pos = 8
ch = {}
while pos < len(d):
    n = d[pos:pos + 4].decode()
    sz = struct.unpack_from('<I', d, pos + 4)[0]
    ch[n] = (pos + 8, sz)
    pos += 8 + sz


def gstr(ptr):
    ln = struct.unpack_from('<I', d, ptr - 4)[0]
    return d[ptr:ptr + ln].decode('utf-8', 'replace')


# STRG: lista de ponteiros para {u32 len, texto}
o, _ = ch['STRG']
scnt = struct.unpack_from('<I', d, o)[0]
strings = [gstr(p + 4) for p in struct.unpack_from('<%dI' % scnt, d, o + 4)]

# Mapa endereço do operando -> nome, pelas cadeias de ocorrência.
refname = {}
o, _ = ch['FUNC']
fcnt = struct.unpack_from('<I', d, o)[0]
for i in range(fcnt):
    np_, occ, addr = struct.unpack_from('<III', d, o + 4 + i * 12)
    nm = gstr(np_)
    for _ in range(occ):
        refname[addr] = nm
        addr += struct.unpack_from('<I', d, addr)[0] & 0x07FFFFFF

o, s = ch['VARI']
# bc>=15: cabeçalho de 3 u32, depois entradas de 5 u32 {name, instancetype, varid, occurrences, first}
p = o + 12
while p + 20 <= o + s:
    np_, itype, vid, occ, addr = struct.unpack_from('<IiiII', d, p)
    p += 20
    if occ == 0 or occ > 1_000_000:
        continue
    nm = gstr(np_)
    for _ in range(occ):
        if addr <= 0 or addr >= len(d):
            break
        # no VARI o first_address aponta para a instrução; o operando (cadeia) vem 4 bytes depois
        refname[addr + 4] = nm
        addr += struct.unpack_from('<I', d, addr + 4)[0] & 0x07FFFFFF

o, _ = ch['CODE']
cnt = struct.unpack_from('<I', d, o)[0]
codes = []
for p in struct.unpack_from('<%dI' % cnt, d, o + 4):
    name_ptr, length, _l, _a, rel, off = struct.unpack_from('<IIHHiI', d, p)
    start = p + 12 + rel
    codes.append((gstr(name_ptr), start, length, off))

OPS = {0x07: 'conv', 0x08: 'mul', 0x09: 'div', 0x0A: 'rem', 0x0B: 'mod', 0x0C: 'add', 0x0D: 'sub',
       0x0E: 'and', 0x0F: 'or', 0x10: 'xor', 0x11: 'neg', 0x12: 'not', 0x13: 'shl', 0x14: 'shr',
       0x15: 'cmp', 0x45: 'pop', 0x84: 'pushi', 0x86: 'dup', 0x9C: 'ret', 0x9D: 'exit', 0x9E: 'popz',
       0xB6: 'b', 0xB7: 'bt', 0xB8: 'bf', 0xBA: 'pushenv', 0xBB: 'popenv', 0xC0: 'push',
       0xC1: 'pushloc', 0xC2: 'pushglb', 0xC3: 'pushbltn', 0xD9: 'call', 0xDA: 'callv', 0xFF: 'break'}
CMP = {1: '<', 2: '<=', 3: '==', 4: '!=', 5: '>=', 6: '>'}
SIZE = {0: 8, 1: 4, 2: 4, 3: 8, 4: 4, 5: 4, 6: 4}


def dis(name, start, length, off):
    print('=====', name, 'len', length, 'off', off)
    a = start + off
    end = start + length
    while a < end:
        w = struct.unpack_from('<I', d, a)[0]
        op = w >> 24
        t1 = (w >> 16) & 0xF
        t2 = (w >> 20) & 0xF
        low = w & 0xFFFF
        rel = a - start
        mn = OPS.get(op, 'op%02x' % op)
        txt = mn
        nxt = a + 4
        if op in (0xC0, 0xC1, 0xC2, 0xC3, 0x84):
            if t1 == 0xF:
                txt += ' %d' % (low if low < 0x8000 else low - 0x10000)
            else:
                sz = SIZE.get(t1, 4)
                v = d[a + 4:a + 4 + sz]
                nxt = a + 4 + sz
                if t1 == 0:
                    txt += ' %r' % struct.unpack('<d', v)[0]
                elif t1 == 6:
                    i = struct.unpack('<I', v)[0]
                    txt += ' "%s"' % (strings[i] if i < len(strings) else '?%d' % i)
                elif t1 == 5:
                    txt += ' var:%s' % refname.get(a + 4, '?')
                elif t1 == 3:
                    txt += ' %d' % struct.unpack('<q', v)[0]
                else:
                    txt += ' %d' % struct.unpack('<i', v)[0]
        elif op == 0x45:
            if t1 == 0xF:
                txt += ' (swap)'
            else:
                txt += ' var:%s' % refname.get(a + 4, '?')
                nxt = a + 8
        elif op == 0xD9:
            txt += ' %s argc=%d' % (refname.get(a + 4, '?'), low)
            nxt = a + 8
        elif op in (0xB6, 0xB7, 0xB8, 0xBA, 0xBB):
            o23 = w & 0x7FFFFF
            if o23 & 0x400000:
                o23 -= 0x800000
            txt += ' -> %d' % (rel + o23 * 4)
        elif op == 0x15:
            txt += ' ' + CMP.get((w >> 8) & 0xFF, '?')
        elif op == 0xFF and t1 == 2:
            txt += ' %d' % struct.unpack_from('<i', d, a + 4)[0]
            nxt = a + 8
        print('%6d  %s' % (rel, txt))
        a = nxt


for nm, st, ln, off in codes:
    if any(t == nm or (t.endswith('*') and t[:-1] in nm) for t in targets):
        dis(nm, st, ln, off)
