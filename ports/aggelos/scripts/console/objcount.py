#!/usr/bin/env python3
# Conta os objetos da cena do Clickteam no aggelos-nx vivo, só lendo /proc/PID/mem (não pausa o jogo).
# Uso (no console, root): objcount.py PID [segundos=0] [intervalo=2]
# Estrutura achada no main (laço quente main.text+0x1348a0): rh = *(*(0x8587118)+232);
# rh+96 = oiList (128 B/entrada, fim em oilOi(+0)=-1, +18 = 1.º objeto, +28 = nº de objetos);
# rh+7304 = objectList (16 B/objeto, +0 = ponteiro); obj+30 = próximo número (negativo = fim).
import struct, sys, time
pid = int(sys.argv[1]); dur = float(sys.argv[2]) if len(sys.argv) > 2 else 0; step = float(sys.argv[3]) if len(sys.argv) > 3 else 2
m = open(f"/proc/{pid}/mem", "rb", buffering=0)
def rd(a, n): m.seek(a); return m.read(n)
def q(a): return struct.unpack("<Q", rd(a, 8))[0]
def i32(a): return struct.unpack("<i", rd(a, 4))[0]
def s16(a): return struct.unpack("<h", rd(a, 2))[0]
def snap():
    rh = q(q(0x8587118) + 232)
    oil = q(rh + 96); objl = q(rh + 7304)
    types = []; total = 0; walked = 0; bad = 0
    for k in range(4096):
        e = oil + k * 128
        if s16(e) == -1: break
        n = i32(e + 28); first = s16(e + 18)
        w = 0; num = first
        while num >= 0 and w < 100000:
            o = q(objl + num * 16)
            if not o: bad += 1; break
            w += 1; num = s16(o + 30)
        total += n; walked += w
        if n or w: types.append((n, w, k, s16(e), s16(e + 16)))
    types.sort(reverse=True)
    return rh, k, total, walked, bad, types
t0 = time.time()
while True:
    try:
        rh, nt, total, walked, bad, types = snap()
        top = " ".join(f"{n}/{w}@{k}(oi{oi},t{t})" for n, w, k, oi, t in types[:8])
        print(f"t={time.time()-t0:5.1f} rh={rh:#x} tipos={nt} com_obj={len(types)} objs={total} percorridos={walked} nulos={bad} top: {top}", flush=True)
    except Exception as ex:
        print(f"t={time.time()-t0:5.1f} erro {ex!r}", flush=True)
    if time.time() - t0 >= dur: break
    time.sleep(step)
