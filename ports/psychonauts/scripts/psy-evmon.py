#!/usr/bin/env python3
"""psy-evmon.py SEGUNDOS SAIDA: registra eventos de tecla/eixo do pad (evdev) com o tempo desde o início."""
import sys, time, select, evdev
dev = next(evdev.InputDevice(p) for p in evdev.list_devices() if any(k in evdev.InputDevice(p).name for k in ("joystick", "Gamepad")))
end = time.time() + float(sys.argv[1]); t0 = time.time()
with open(sys.argv[2], "w") as out:
    out.write(f"{dev.path} {dev.name} {dev.info}\n")
    while time.time() < end:
        r, _, _ = select.select([dev.fd], [], [], 0.5)
        if not r: continue
        for e in dev.read():
            if e.type in (evdev.ecodes.EV_KEY, evdev.ecodes.EV_ABS) and not (e.type == evdev.ecodes.EV_ABS and abs(e.value) < 2000 and e.code < 6):
                name = evdev.ecodes.bytype[e.type].get(e.code, e.code)
                out.write(f"{time.time()-t0:7.2f} {name} {e.value}\n"); out.flush()
