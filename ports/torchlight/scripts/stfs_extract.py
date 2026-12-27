"""Extrai um pacote STFS (LIVE/CON do Xbox 360) para uma pasta. Uso: stfs_extract.py <pacote> <destino>
Formato conforme py360/Xenia (só leitura). doster00."""
import os, struct, sys

pkg, out = sys.argv[1], sys.argv[2]
f = open(pkg, "rb")
d = f.read()
hdr = struct.unpack(">I", d[0x340:0x344])[0]
sep = d[0x37B]
ft_count = struct.unpack("<H", d[0x37C:0x37E])[0]
ft_block = int.from_bytes(d[0x37E:0x381], "little")
base = (hdr + 0xFFF) & 0xF000
shift = 0 if (base >> 12) == 0xB else 1   # pacote só leitura: uma tabela de hash por nível


def fix(b):
    adj = 0
    if b >= 0xAA:
        adj += ((b // 0xAA) + 1) << shift
    if b >= 0x70E4:
        adj += ((b // 0x70E4) + 1) << shift
    return b + adj


def block(b):
    o = base + ((fix(b) + (1 << shift)) << 12)   # a 1.ª tabela de hash ocupa o início
    return d[o:o + 0x1000]


def hash_entry(b):
    # tabela de nível 0 que cobre o bloco b
    t = b // 0xAA
    tb = t * 0xAA
    o = base + (fix(tb) << 12)   # a tabela fica logo antes do 1.º bloco que cobre
    if tb == 0:
        # a 1.ª tabela de nível 0 vem depois da de nível 1 quando existir
        pass
    e = o + (b % 0xAA) * 0x18
    return d[e:e + 0x18]


def nxt(b):
    return int.from_bytes(hash_entry(b)[0x15:0x18], "big")


tbl = b""
b = ft_block
for _ in range(ft_count):
    tbl += block(b)
    b = nxt(b)

entries = []
for i in range(0, len(tbl), 0x40):
    e = tbl[i:i + 0x40]
    fl = e[0x28]
    ln = fl & 0x3F
    if ln == 0:
        entries.append(None)
        continue
    name = e[:ln].decode("latin-1")
    nblk = int.from_bytes(e[0x29:0x2C], "little")
    start = int.from_bytes(e[0x2F:0x32], "little")
    parent = struct.unpack(">h", e[0x32:0x34])[0]
    size = struct.unpack(">I", e[0x34:0x38])[0]
    entries.append((name, fl, nblk, start, parent, size))

paths = {}
def path(i):
    if i in paths:
        return paths[i]
    name, fl, nblk, start, parent, size = entries[i]
    p = name if parent == -1 else os.path.join(path(parent), name)
    paths[i] = p
    return p

print('ft', ft_count, ft_block, 'shift', shift, [e[0] for e in entries if e][:8], file=sys.stderr)
for i, ent in enumerate(entries):
    if ent is None:
        continue
    name, fl, nblk, start, parent, size = ent
    p = os.path.join(out, path(i))
    if fl & 0x80:
        os.makedirs(p, exist_ok=True)
        continue
    os.makedirs(os.path.dirname(p) or out, exist_ok=True)
    buf = bytearray()
    b = start
    for k in range(nblk):
        buf += block(b)
        b = b + 1 if fl & 0x40 else nxt(b)
    open(p, "wb").write(bytes(buf[:size]))
    print(size, path(i))
