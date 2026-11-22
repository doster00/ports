#!/usr/bin/env python3
"""Reduz as texturas do game.droid (GameMaker, Swords of Ditto) pela metade, num arquivo NOVO.

Uso: python3 halve_droid.py game.droid game-half.droid [--min-area 131072] [--limit N]

O que muda: cada pagina de textura grande (PNG) vira a metade em largura e altura; no TPAG, so o retangulo de ORIGEM
(SourceX/Y/W/H) de cada sprite e dividido por 2: o tamanho de desenho (Target*) e o Bounding ficam iguais, entao o
motor estica a textura de volta (o jogo ja faz isso: tem sprites com origem 1024x512 e desenho 4096x2048).
Como o TXTR vem logo antes do AUDO (o ultimo chunk), so os enderecos do AUDO e o tamanho do FORM precisam de ajuste.
"""
import io, mmap, struct, sys, time
from PIL import Image

args = [a for a in sys.argv[1:] if not a.startswith('--')]
opt = {a.split('=')[0]: a.split('=')[1] for a in sys.argv[1:] if a.startswith('--') and '=' in a}
src, dst = args[0], args[1]
MIN_AREA = int(opt.get('--min-area', 512 * 256))
LIMIT = int(opt.get('--limit', 10 ** 9))
ALIGN = 128

f = open(src, 'rb')
m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
tag, form_size = struct.unpack('<4sI', m[0:8])
assert tag == b'FORM' and form_size + 8 == len(m), 'nao parece um game.droid'
chunks = {}
order = []
pos = 8
while pos < len(m):
    t, s = struct.unpack('<4sI', m[pos:pos + 8])
    chunks[t.decode()] = (pos, s)
    order.append(t.decode())
    pos += 8 + s
assert order[-2:] == ['TXTR', 'AUDO'], 'ordem inesperada dos chunks: %s' % order[-4:]
T, TS = chunks['TXTR']
A, AS = chunks['AUDO']
P, PS = chunks['TPAG']
assert T + 8 + TS == A, 'TXTR nao termina onde o AUDO comeca'
print('TXTR@%d (%.1f MB)  AUDO@%d (%.1f MB)  TPAG@%d' % (T, TS / 1e6, A, AS / 1e6, P))

# --- tabela do TXTR: ponteiros para entradas de 3 palavras (scaled, mips, offset do blob) ---
n = struct.unpack('<I', m[T + 8:T + 12])[0]
ptrs = struct.unpack('<%dI' % n, m[T + 12:T + 12 + 4 * n])
ents = [struct.unpack('<3I', m[p:p + 12]) for p in ptrs]
assert ptrs[0] == T + 12 + 4 * n and all(ptrs[i + 1] - ptrs[i] == 12 for i in range(n - 1)), 'layout do TXTR diferente do esperado'
starts = sorted(e[2] for e in ents)
ends = {s: (starts[i + 1] if i + 1 < len(starts) else A) for i, s in enumerate(starts)}

# --- paginas usadas por FONTES: as letras sao achadas por coordenadas em pixel dentro da pagina, entao ficam como estao ---
F, FS = chunks['FONT']
P0 = struct.unpack('<I', m[P + 8:P + 12])[0]
fn = struct.unpack('<I', m[F + 8:F + 12])[0]
font_pages = set()
for fp in struct.unpack('<%dI' % fn, m[F + 12:F + 12 + 4 * fn]):
    tpe = struct.unpack('<I', m[fp + 28:fp + 32])[0]        # TPAG entry da fonte
    font_pages.add(struct.unpack('<H', m[tpe + 20:tpe + 22])[0])
print('fontes: %d, paginas de fonte mantidas inteiras: %s' % (fn, sorted(font_pages)))

t0 = time.time()
new_blobs = []
halved = {}          # indice da pagina -> (largura antiga, altura antiga)
old_total = new_total = 0
for i, e in enumerate(ents):
    raw = bytes(m[e[2]:ends[e[2]]])
    old_total += len(raw)
    keep = True
    if e[0] == 0 and i < LIMIT and i not in font_pages:
        im = Image.open(io.BytesIO(raw))
        w, h = im.size
        if w * h >= MIN_AREA and w % 2 == 0 and h % 2 == 0:
            im = im.convert('RGBA').convert('RGBa')           # alpha pre-multiplicado: sem halos escuros nas bordas
            im = im.resize((w // 2, h // 2), Image.BOX).convert('RGBA')
            buf = io.BytesIO()
            im.save(buf, 'PNG', compress_level=6)
            raw = buf.getvalue()
            halved[i] = (w, h)
            keep = False
    new_blobs.append(raw)
    new_total += len(raw)
    if i % 50 == 0:
        print('  textura %d/%d  %.0fs  %.0f MB -> %.0f MB' % (i, n, time.time() - t0, old_total / 1e6, new_total / 1e6), flush=True)
print('paginas reduzidas: %d de %d;  PNGs %.1f MB -> %.1f MB  (%.0fs)' % (len(halved), n, old_total / 1e6, new_total / 1e6, time.time() - t0))

# --- novo TXTR ---
cur = T + 8 + 4 + 4 * n + 12 * n
offs = []
for raw in new_blobs:
    cur = (cur + ALIGN - 1) // ALIGN * ALIGN
    offs.append(cur)
    cur += len(raw)
txtr_end = (cur + ALIGN - 1) // ALIGN * ALIGN
new_txtr = bytearray(txtr_end - T)
struct.pack_into('<4sI', new_txtr, 0, b'TXTR', txtr_end - T - 8)
struct.pack_into('<I', new_txtr, 8, n)
base = T + 12 + 4 * n
for i in range(n):
    struct.pack_into('<I', new_txtr, 12 + 4 * i, base + 12 * i)
    struct.pack_into('<3I', new_txtr, 12 + 4 * n + 12 * i, ents[i][0], ents[i][1], offs[i])
    new_txtr[offs[i] - T:offs[i] - T + len(new_blobs[i])] = new_blobs[i]
delta = txtr_end - A                                          # (negativo: o arquivo encolhe)
assert delta % ALIGN == 0

# --- TPAG: so o retangulo de origem das paginas reduzidas ---
head = bytearray(m[0:T])
cnt = struct.unpack('<I', head[P + 8:P + 12])[0]
tp = struct.unpack('<%dI' % cnt, head[P + 12:P + 12 + 4 * cnt])
changed = 0
for p in tp:
    sx, sy, sw, sh, tx, ty, tw, th, bw, bh, pid = struct.unpack('<11H', head[p:p + 22])
    if pid in halved:
        nx, ny = sx // 2, sy // 2
        nw, nh = (sx + sw + 1) // 2 - nx, (sy + sh + 1) // 2 - ny
        struct.pack_into('<4H', head, p, nx, ny, max(nw, 1), max(nh, 1))
        changed += 1
print('TPAG: %d de %d entradas ajustadas' % (changed, cnt))

# --- AUDO: copia com os ponteiros deslocados ---
au = bytearray(m[A:A + 8 + AS])
ac = struct.unpack('<I', au[8:12])[0]
for i in range(ac):
    v = struct.unpack('<I', au[12 + 4 * i:16 + 4 * i])[0]
    struct.pack_into('<I', au, 12 + 4 * i, v + delta)
struct.pack_into('<I', head, 4, len(head) + len(new_txtr) + len(au) - 8)      # tamanho do FORM
with open(dst, 'wb') as o:
    o.write(head); o.write(new_txtr); o.write(au)
print('pronto: %s  %.1f MB (era %.1f MB)' % (dst, (len(head) + len(new_txtr) + len(au)) / 1e6, len(m) / 1e6))
