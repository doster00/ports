#!/usr/bin/env python3
"""inj.py "20:a 30:plus/500 40:right/3000" : envia botões ao socket COTM_INPUT_DIAGNOSTIC do runtime (segundos desde o início)."""
import sys, time, glob, os, socket, struct
B = {"a":1,"b":2,"x":4,"y":8,"l":64,"r":128,"zl":256,"zr":512,"plus":1024,"minus":2048,"left":4096,"up":8192,"right":16384,"down":32768}
t0 = time.time(); start = t0
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
for item in sys.argv[1].split():
    at, name = item.split(":"); ms = 300
    if "/" in name: name, ms = name.split("/"); ms = int(ms)
    while time.time() - t0 < float(at): time.sleep(0.05)
    socks = sorted(glob.glob("/tmp/cotm-input-*/buttons.sock"), key=os.path.getmtime)
    if not socks: print("sem socket", flush=True); continue
    bits = 0
    for n in name.split("+"): bits |= B[n]
    left = ms
    while left > 0:
        chunk = min(left, 2000)
        try: s.sendto(struct.pack("<QII", bits, chunk, 0), socks[-1])
        except OSError as e: print("erro", e, flush=True); break
        time.sleep(chunk / 1000.0); left -= chunk
    print(f"{time.time()-t0:6.1f}s {name} {ms}ms", flush=True)
