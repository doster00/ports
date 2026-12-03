#!/usr/bin/env python3
# Despeja as instâncias do tipo com mais objetos (ou do índice de oiList dado): campos int32 que variam entre instâncias.
# Uso (root): objdump.py PID [indice_oilist|-1] [bytes=0x180] [amostras=12]
import struct, sys, collections
pid = int(sys.argv[1]); want = int(sys.argv[2]) if len(sys.argv) > 2 else -1
size = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0x180; ns = int(sys.argv[4]) if len(sys.argv) > 4 else 12
m = open(f"/proc/{pid}/mem", "rb", buffering=0)
def rd(a, n): m.seek(a); return m.read(n)
q = lambda a: struct.unpack("<Q", rd(a, 8))[0]; i32 = lambda a: struct.unpack("<i", rd(a, 4))[0]; s16 = lambda a: struct.unpack("<h", rd(a, 2))[0]
rh = q(q(0x8587118) + 232); oil = q(rh + 96); objl = q(rh + 7304)
best = None
for k in range(4096):
    e = oil + k * 128
    if s16(e) == -1: break
    n = i32(e + 28)
    if (want < 0 and (best is None or n > best[1])) or k == want: best = (k, n)
k, n = best; e = oil + k * 128
print(f"oiList[{k}] oi={s16(e)} tipo={s16(e+16)} n={n}; entrada: {rd(e,128).hex()}")
objs = []; num = s16(e + 18)
while num >= 0 and len(objs) < 100000:
    o = q(objl + num * 16); objs.append((num, o, rd(o, size))); num = s16(o + 30)
cols = size // 4
vals = [[struct.unpack_from("<i", b, c * 4)[0] for c in range(cols)] for _, _, b in objs]
print(f"instâncias={len(objs)}; campos que variam (off: distintos, min..max, mais comuns):")
for c in range(cols):
    col = [v[c] for v in vals]; cnt = collections.Counter(col)
    if len(cnt) > 1:
        print(f"  +{c*4:#05x}: {len(cnt):4d} distintos  {min(col)}..{max(col)}  {cnt.most_common(3)}")
print("constantes não nulas:", " ".join(f"+{c*4:#x}={vals[0][c]:#x}" for c in range(cols) if vals[0][c] and all(v[c] == vals[0][c] for v in vals))[:1500])
for num, o, b in objs[:ns]:
    print(f"#{num} {o:#x} " + " ".join(f"{struct.unpack_from('<i', b, c*4)[0]}" for c in range(min(cols, 64))))
