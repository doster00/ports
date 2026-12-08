#!/usr/bin/env python3
"""Injeta botões no controle do R36S (GO-Super Gamepad) para navegar em testes; não valida mapa de botões.
Uso: inject.py "190:start 200:a 210:a/1.0" (segundos desde o início : botão[/segundos segurando])."""
import sys, time, evdev
from evdev import ecodes as e
KEYS = {"a": 305, "b": 304, "x": 307, "y": 308, "l": 310, "r": 311, "l2": 312, "r2": 313,
        "up": 544, "down": 545, "left": 546, "right": 547, "select": 704, "start": 705}
dev = next(evdev.InputDevice(p) for p in evdev.list_devices() if "Gamepad" in evdev.InputDevice(p).name)
t0 = time.time()
for item in sys.argv[1].split():
    at, name = item.split(":")
    hold = 0.35
    if "/" in name:
        name, h = name.split("/"); hold = float(h)
    while time.time() - t0 < float(at):
        time.sleep(0.05)
    code = KEYS[name]
    end = time.time() + hold
    while time.time() < end:
        dev.write(e.EV_KEY, code, 1); dev.syn(); time.sleep(0.008)
    dev.write(e.EV_KEY, code, 0); dev.syn()
    print(f"{time.time() - t0:6.1f}s {name}", flush=True)
