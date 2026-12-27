#!/usr/bin/env python3
"""Roteiro guiado pelo log do jogo (no console). uso: drive.py <pasta de saida> <roteiro>
Passos separados por ';':  until REGEX btn cada_s limite_s  (aperta btn ate o log mostrar REGEX; btn '-' so espera; 'b,start' alterna)
 press btn [s] | sleep s | shot | census | gccensus | prof s | dump nome (smaps+gpu) | mark texto | skipcut limite (pula cena: select/b ate HUD)
O log conta so a partir do ponto em que o passo anterior casou. Sai com 3 se um 'until' estourar o limite, 4 se o jogo sair."""
import sys, time, re, os, subprocess, evdev
from evdev import ecodes as e
G = "/roms/ports/souldiers"; O = sys.argv[1]; T0 = time.time()
KEYS = {"a": e.BTN_SOUTH, "b": e.BTN_EAST, "x": e.BTN_NORTH, "y": e.BTN_WEST, "l": e.BTN_TL, "r": e.BTN_TR, "l2": e.BTN_TL2, "r2": e.BTN_TR2,
        "start": e.BTN_START, "select": e.BTN_SELECT, "up": e.BTN_DPAD_UP, "down": e.BTN_DPAD_DOWN, "left": e.BTN_DPAD_LEFT, "right": e.BTN_DPAD_RIGHT}
dev = next(evdev.InputDevice(p) for p in evdev.list_devices() if any(k in evdev.InputDevice(p).name for k in ("joystick", "Gamepad")))
if e.BTN_START not in dev.capabilities().get(e.EV_KEY, []): KEYS["start"], KEYS["select"] = e.BTN_TRIGGER_HAPPY2, e.BTN_TRIGGER_HAPPY1
pos = 0
def say(*a): print(f"{time.time()-T0:7.1f}s", *a, flush=True)
def pid():
    r = subprocess.run(["pgrep", "-x", "ua_host"], capture_output=True, text=True).stdout.split(); return r[0] if r else None
def flogt():
    try:
        with open('/tmp/so-frames.txt','rb') as f: f.seek(0,2); f.seek(max(0,f.tell()-4000)); b=f.read().split(b'\n')
        return [l.split()[1].decode() for l in b if l.startswith(b'F ') and len(l.split())==4][-1]
    except Exception: return '-'
def press(names, hold=0.35):
    ks = [KEYS[n] for n in names.split("+")]; end = time.time() + hold
    while time.time() < end:
        for k in ks: dev.write(e.EV_KEY, k, 1)
        dev.syn(); time.sleep(0.01)
    for k in ks: dev.write(e.EV_KEY, k, 0)
    dev.syn()
def seen(rx):
    global pos
    try:
        with open(G + "/log.txt", "rb") as f: f.seek(pos); b = f.read()
    except OSError: return False
    m = re.search(rx.encode(), b)
    if m: pos += m.end()
    return bool(m)
def until(rx, btn, every, limit):
    t = time.time(); last = 0; n = 0
    while not seen(rx):
        if time.time() - t > limit: say("LIMITE em", rx); return 3
        if time.time() - T0 > 40 and not pid(): say("o jogo saiu"); return 4
        if btn != "-" and time.time() - last > every: last = time.time(); press(btn.split(",")[n % len(btn.split(","))]); n += 1
        time.sleep(0.25)
    say("ok", rx, f"({time.time()-t:.0f} s)"); return 0
while not pid(): time.sleep(0.3)
rc = 0
for st in [s.strip() for s in sys.argv[2].split(";") if s.strip()]:
    f = st.split(); c = f[0]
    if c == "until": rc = until(f[1], f[2], float(f[3]), float(f[4]))
    elif c == "press": press(f[1], float(f[2]) if len(f) > 2 else 0.35); say(st)
    elif c == "sleep": time.sleep(float(f[1]))
    elif c == "shot": open(G + "/shot.req", "w").close(); say("shot"); time.sleep(0.6)
    elif c == "census": open(G + "/census.req", "w").close(); say("census"); time.sleep(4)
    elif c == "gccensus": open(G + "/gccensus.req", "w").close(); say("gccensus"); time.sleep(6)   # UA_GC_CENSUS: coleta completa + censo do heap
    elif c == "prof": open(G + "/prof.req", "w").write(f[1]); say(st); time.sleep(float(f[1]) + 3)
    elif c == "mark": time.sleep(2.2); say("MARCA", " ".join(f[1:]), "frames", flogt())   # (o log de quadros vai ao disco a cada 2 s)
    elif c == "thr":   # CPU de cada thread em f[1] segundos (thr-N.txt)
        def snap():
            r = {}
            for t in os.listdir(f"/proc/{pid()}/task"):
                try:
                    b = open(f"/proc/{pid()}/task/{t}/stat").read(); q = b[b.rindex(")") + 2:].split(); r[t] = (b[b.index("(") + 1:b.rindex(")")], int(q[11]) + int(q[12]))
                except OSError: pass
            return r
        a = snap(); t0 = time.time(); time.sleep(float(f[1])); b = snap(); d = time.time() - t0
        l = sorted(((b[k][1] - a[k][1]) / d, b[k][0]) for k in b if k in a)[::-1]; say("THR", " ".join(f"{n.replace(' ', '_')}={c:.0f}%" for c, n in l if c >= 1))
    elif c == "dump":
        p = pid(); say(st); os.system(f"cat /proc/{p}/smaps > {O}/smaps-{f[1]}.txt; cat /sys/kernel/debug/mali0/gpu_memory > {O}/gpu-{f[1]}.txt; cat /proc/meminfo > {O}/meminfo-{f[1]}.txt")
    else: say("passo desconhecido", st)
    if rc: open(G + "/shot.req", "w").close(); time.sleep(3); break
say("fim rc", rc); sys.exit(rc)
