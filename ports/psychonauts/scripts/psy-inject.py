#!/usr/bin/env python3
"""Injeta botões no controle do console para navegar em testes (não valida mapa de botões).
Uso: inject.py "35:start 40:a 45:down" (segundos desde o início : botão).
Eixos: "200:ABS_Y-/3.0" segura o eixo no mínimo (- ) ou máximo (+) por 3 s e volta ao centro
(ABS_X/ABS_Y = analógico esquerdo, ABS_RX/ABS_RY = direito no R36S)."""
import sys, time, evdev
from evdev import ecodes as e
KEYS = {"a": e.BTN_SOUTH, "b": e.BTN_EAST, "x": e.BTN_NORTH, "y": e.BTN_WEST, "start": e.BTN_START,
        "select": e.BTN_SELECT, "l": e.BTN_TL, "r": e.BTN_TR, "up": e.BTN_DPAD_UP, "down": e.BTN_DPAD_DOWN,
        "left": e.BTN_DPAD_LEFT, "right": e.BTN_DPAD_RIGHT}
dev = next(evdev.InputDevice(p) for p in evdev.list_devices() if any(k in evdev.InputDevice(p).name for k in ("joystick", "Gamepad")))
# R36S/dArkOS: sem BTN_START/BTN_SELECT; START = TRIGGER_HAPPY2 (b13), SELECT = TRIGGER_HAPPY1 (b12) no gamecontrollerdb.
caps = dev.capabilities().get(e.EV_KEY, [])
if e.BTN_START not in caps and e.BTN_TRIGGER_HAPPY2 in caps:
    KEYS["start"], KEYS["select"] = e.BTN_TRIGGER_HAPPY2, e.BTN_TRIGGER_HAPPY1
t0 = time.time()
for item in sys.argv[1].split():
    at, name = item.split(":")
    hold = 0.35
    if "/" in name:
        name, h = name.split("/"); hold = float(h)
    while time.time() - t0 < float(at):
        time.sleep(0.05)
    import subprocess
    if subprocess.run(["pgrep", "-x", "emulationstatio"], capture_output=True).returncode == 0:
        print(f"{time.time() - t0:6.1f}s {name} IGNORADO: EmulationStation ativo", flush=True); continue
    if name.startswith("ABS_"):
        axis = getattr(e, name[:-1]); info = dev.absinfo(axis)
        value = info.min if name[-1] == "-" else info.max
        centre = (info.min + info.max) // 2
        end = time.time() + hold
        while time.time() < end:
            dev.write(e.EV_ABS, axis, value); dev.syn(); time.sleep(0.02)
        dev.write(e.EV_ABS, axis, centre); dev.syn()
        print(f"{time.time() - t0:6.1f}s {name}", flush=True)
        continue
    code = KEYS[name]
    end = time.time() + hold
    while time.time() < end:
        dev.write(e.EV_KEY, code, 1); dev.syn(); time.sleep(0.008)
    dev.write(e.EV_KEY, code, 0); dev.syn()
    print(f"{time.time() - t0:6.1f}s {name}", flush=True)
